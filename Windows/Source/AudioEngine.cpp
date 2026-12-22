#include "AudioEngine.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>
#include <limits>

namespace audiochain {
namespace {
using Graph = juce::AudioProcessorGraph;

// A real processor is also available on a clean machine with no vendor plugins.
// This fixed default is intentionally an exactly representable multiplication.
class GainProcessor final : public juce::AudioProcessor {
public:
    GainProcessor() : juce::AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                                          .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
        addParameter(gain = new juce::AudioParameterFloat(juce::ParameterID("gain", 1), "Gain",
                                                         juce::NormalisableRange<float>(0.0f, 2.0f), 0.5f));
    }
    const juce::String getName() const override { return "Gain"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainInputChannels() == 2 && l.getMainOutputChannels() == 2;
    }
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override { buffer.applyGain(gain->get()); }
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor(*this); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& state) override {
        const float value = gain->get();
        state.replaceAll(&value, sizeof(value));
    }
    void setStateInformation(const void* data, int length) override {
        if (length != static_cast<int>(sizeof(float))) return;
        float value;
        std::memcpy(&value, data, sizeof(value));
        if (std::isfinite(value) && value >= 0 && value <= 2)
            gain->setValueNotifyingHost(gain->convertTo0to1(value));
    }
private:
    juce::AudioParameterFloat* gain = nullptr;
};

float peak(const float* data, int samples) noexcept {
    if (data == nullptr) return 0;
    float result = 0;
    for (int i = 0; i < samples; ++i) result = std::max(result, std::abs(data[i]));
    return result;
}
float db(float value) noexcept { return juce::Decibels::gainToDecibels(value, -100.0f); }

juce::String configureStereo(juce::AudioProcessor& processor, bool generator) {
    processor.disableNonMainBuses();
    auto layout = processor.getBusesLayout();
    if (layout.outputBuses.isEmpty()) return juce::String::fromUTF8("У плагина нет аудиовыхода.");
    for (auto& bus : layout.outputBuses) bus = juce::AudioChannelSet::disabled();
    layout.outputBuses.getReference(0) = juce::AudioChannelSet::stereo();
    for (auto& bus : layout.inputBuses) bus = juce::AudioChannelSet::disabled();
    if (!generator) {
        if (layout.inputBuses.isEmpty()) return juce::String::fromUTF8("У эффекта нет аудиовхода.");
        layout.inputBuses.getReference(0) = juce::AudioChannelSet::stereo();
    }
    if (!processor.setBusesLayout(layout)) return juce::String::fromUTF8("Плагин не поддерживает выбранный стереоформат.");
    return {};
}
}

AudioEngine::AudioEngine() { juce::addDefaultFormatsToManager(formats); }
AudioEngine::~AudioEngine() { stop(); }

juce::String AudioEngine::buildGraph(const GraphDocument& document, double rate, int frames, bool activeOnly) {
    const auto validation = document.validate(activeOnly);
    if (!validation.empty()) return juce::String::fromUTF8(validation.c_str());
    graph.clear();
    graph.setPlayConfigDetails(2, 2, rate, frames);
    std::set<NodeId> active;
    if (activeOnly) {
        const auto order = document.activeOrder();
        active.insert(order.begin(), order.end());
    } else {
        for (const auto& block : document.blocks) active.insert(block.id);
    }
    for (const auto& block : document.blocks) {
        if (active.count(block.id) == 0) continue;
        std::unique_ptr<juce::AudioProcessor> processor;
        if (block.kind == NodeKind::source)
            processor = std::make_unique<Graph::AudioGraphIOProcessor>(Graph::AudioGraphIOProcessor::audioInputNode);
        else if (block.kind == NodeKind::output)
            processor = std::make_unique<Graph::AudioGraphIOProcessor>(Graph::AudioGraphIOProcessor::audioOutputNode);
        else if (block.pluginXml == "builtin:gain")
            processor = std::make_unique<GainProcessor>();
        else {
            const auto xml = juce::parseXML(juce::String::fromUTF8(block.pluginXml.c_str()));
            juce::PluginDescription description;
            if (xml == nullptr || !description.loadFromXml(*xml) || description.pluginFormatName != "VST3")
                return juce::String::fromUTF8("Неверное описание VST3: ") + juce::String::fromUTF8(block.name.c_str());
            if (!formats.doesPluginStillExist(description))
                return juce::String::fromUTF8("VST3 не найден: ") + description.name + "\n" + description.fileOrIdentifier;
            juce::String error;
            processor = formats.createPluginInstance(description, rate, frames, error);
            if (processor == nullptr) return juce::String::fromUTF8("Не удалось загрузить ") + description.name + ": " + error;
        }
        if (block.kind == NodeKind::plugin) {
            const auto layoutError = configureStereo(*processor, block.generator);
            if (layoutError.isNotEmpty()) return juce::String::fromUTF8(block.name.c_str()) + ": " + layoutError;
            if (!block.stateBase64.empty()) {
                juce::MemoryBlock state;
                if (!state.fromBase64Encoding(juce::String::fromUTF8(block.stateBase64.c_str())))
                    return juce::String::fromUTF8("Повреждено состояние плагина: ") + juce::String::fromUTF8(block.name.c_str());
                if (state.getSize() > static_cast<size_t>(std::numeric_limits<int>::max()))
                    return juce::String::fromUTF8("Слишком большое состояние плагина.");
                processor->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
                // A preset may change bus layouts. Restore the explicitly selected host layout.
                const auto restoredLayoutError = configureStereo(*processor, block.generator);
                if (restoredLayoutError.isNotEmpty()) return juce::String::fromUTF8(block.name.c_str()) + ": " + restoredLayoutError;
            }
        }
        auto node = graph.addNode(std::move(processor), Graph::NodeID(block.id));
        if (node == nullptr) return juce::String::fromUTF8("Не удалось создать узел графа.");
        node->setBypassed(block.bypass);
    }
    for (const auto& wire : document.wires) {
        if (active.count(wire.from) == 0 || active.count(wire.to) == 0) continue;
        for (int channel = 0; channel < 2; ++channel)
            if (!graph.addConnection({{Graph::NodeID(wire.from), channel}, {Graph::NodeID(wire.to), channel}}))
                return juce::String::fromUTF8("Не удалось соединить стереоканалы плагинов.");
    }
    graph.rebuild();
    return {};
}

juce::String AudioEngine::prepareEditors(const GraphDocument& document) {
    if (isRunning()) return juce::String::fromUTF8("Остановите звук перед изменением цепочки.");
    player.setProcessor(nullptr);
    graph.releaseResources();
    const auto result = buildGraph(document, document.sampleRate, document.bufferSize, false);
    if (result.isNotEmpty()) graph.clear();
    return result;
}

juce::String AudioEngine::start(const GraphDocument& document) {
    stop();
    {
        const juce::ScopedLock lock(errorLock);
        lastError.clear();
    }
    auto fail = [this](const juce::String& error) {
        stop();
        const juce::ScopedLock lock(errorLock);
        lastError = error;
        return error;
    };
    const auto validation = document.validate(true);
    if (!validation.empty()) return fail(juce::String::fromUTF8(validation.c_str()));
    const auto order = document.activeOrder();
    const bool usesInput = std::any_of(order.begin(), order.end(), [&](NodeId id) {
        const auto* block = document.find(id);
        return block != nullptr && block->kind == NodeKind::source;
    });
    const juce::String typeName = juce::String::fromUTF8(document.deviceType.c_str());
    const juce::String inputName = usesInput ? juce::String::fromUTF8(document.inputDevice.c_str()) : juce::String();
    const juce::String outputName = juce::String::fromUTF8(document.outputDevice.c_str());
    if (outputName.isEmpty() || (usesInput && inputName.isEmpty()))
        return fail(juce::String::fromUTF8("Выберите источник и выход в настройках блоков."));
    juce::AudioIODeviceType* selectedType = nullptr;
    for (auto* type : devices.getAvailableDeviceTypes())
        if (type->getTypeName() == typeName) { selectedType = type; break; }
    if (selectedType == nullptr) return fail(juce::String::fromUTF8("Аудиодрайвер недоступен: ") + typeName);
    selectedType->scanForDevices();
    if (!selectedType->getDeviceNames(false).contains(outputName))
        return fail(juce::String::fromUTF8("Выбранный выход недоступен: ") + outputName);
    if (usesInput && !selectedType->getDeviceNames(true).contains(inputName))
        return fail(juce::String::fromUTF8("Выбранный источник недоступен: ") + inputName);

    // Passing exact XML avoids setCurrentAudioDeviceType(), which may open a default
    // endpoint while switching backends. Defaults are never changed by this host.
    juce::XmlElement setup("DEVICESETUP");
    setup.setAttribute("deviceType", typeName);
    setup.setAttribute("audioInputDeviceName", inputName);
    setup.setAttribute("audioOutputDeviceName", outputName);
    setup.setAttribute("audioDeviceRate", document.sampleRate);
    setup.setAttribute("audioDeviceBufferSize", document.bufferSize);
    setup.setAttribute("audioDeviceInChans", usesInput ? "11" : "0");
    setup.setAttribute("audioDeviceOutChans", "11");
    const auto openError = devices.initialise(usesInput ? 2 : 0, 2, &setup, false);
    if (openError.isNotEmpty()) return fail(openError);
    auto* device = devices.getCurrentAudioDevice();
    const auto actual = devices.getAudioDeviceSetup();
    if (device == nullptr || actual.outputDeviceName != outputName || actual.inputDeviceName != inputName)
        return fail(juce::String::fromUTF8("Аудиоустройства изменились при открытии. Выберите их повторно."));
    if (device->getActiveOutputChannels().countNumberOfSetBits() != 2)
        return fail(juce::String::fromUTF8("Эта версия поддерживает стереовыход: выберите устройство с двумя выходными каналами."));
    if (usesInput && device->getActiveInputChannels().isZero())
        return fail(juce::String::fromUTF8("У выбранного источника нет активных входных каналов."));
    if (std::abs(device->getCurrentSampleRate() - document.sampleRate) > 0.5)
        return fail(juce::String::fromUTF8("Устройство не приняло частоту ") + juce::String(document.sampleRate, 0) + juce::String::fromUTF8(" Гц. Выберите поддерживаемую частоту."));
    const auto graphError = buildGraph(document, device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
    if (graphError.isNotEmpty()) return fail(graphError);
    inputL.store(0); inputR.store(0); outputL.store(0); outputR.store(0); callbackCount.store(0);
    player.setProcessor(&graph);
    running.store(true, std::memory_order_release);
    devices.addAudioCallback(this);
    return {};
}

void AudioEngine::stop() {
    running.store(false, std::memory_order_release);
    devices.removeAudioCallback(this);
    player.setProcessor(nullptr);
    devices.closeAudioDevice();
    graph.clear();
}

void AudioEngine::setBypass(NodeId id, bool bypass) {
    if (auto* node = graph.getNodeForId(Graph::NodeID(id))) node->setBypassed(bypass);
}

void AudioEngine::captureStates(GraphDocument& document) {
    // Called on the message thread, never from the audio callback.
    for (auto& block : document.blocks) {
        if (block.kind != NodeKind::plugin) continue;
        if (auto* node = graph.getNodeForId(Graph::NodeID(block.id))) {
            juce::MemoryBlock state;
            node->getProcessor()->getStateInformation(state);
            block.stateBase64 = state.toBase64Encoding().toStdString();
        }
    }
}

juce::AudioProcessorEditor* AudioEngine::createEditor(NodeId id) {
    if (auto* node = graph.getNodeForId(Graph::NodeID(id))) {
        auto* processor = node->getProcessor();
        if (processor->getActiveEditor() != nullptr) return nullptr; // UI reuses its own existing window.
        if (auto* editor = processor->createEditorIfNeeded()) return editor;
        return new juce::GenericAudioProcessorEditor(*processor);
    }
    return nullptr;
}

EngineMetrics AudioEngine::metrics() const {
    EngineMetrics result;
    result.inputLeft = db(inputL.load()); result.inputRight = db(inputR.load());
    result.outputLeft = db(outputL.load()); result.outputRight = db(outputR.load());
    result.audioLoad = devices.getCpuUsage(); result.callbacks = callbackCount.load();
    if (auto* device = devices.getCurrentAudioDevice()) {
        result.sampleRate = device->getCurrentSampleRate(); result.bufferSize = device->getCurrentBufferSizeSamples();
        if (result.sampleRate > 0) {
            result.inputLatencyMs = 1000.0 * device->getInputLatencyInSamples() / result.sampleRate;
            result.outputLatencyMs = 1000.0 * device->getOutputLatencyInSamples() / result.sampleRate;
        }
    }
    { const juce::ScopedLock lock(errorLock); result.error = lastError; }
    return result;
}

void AudioEngine::audioDeviceIOCallbackWithContext(const float* const* input, int inputs,
    float* const* output, int outputs, int samples, const juce::AudioIODeviceCallbackContext& context) {
    if (!running.load(std::memory_order_acquire)) {
        for (int c = 0; c < outputs; ++c) if (output[c] != nullptr) juce::FloatVectorOperations::clear(output[c], samples);
        return;
    }
    inputL.store(inputs > 0 ? peak(input[0], samples) : 0, std::memory_order_relaxed);
    inputR.store(inputs > 1 ? peak(input[1], samples) : (inputs == 1 ? inputL.load(std::memory_order_relaxed) : 0), std::memory_order_relaxed);
    player.audioDeviceIOCallbackWithContext(input, inputs, output, outputs, samples, context);
    outputL.store(outputs > 0 ? peak(output[0], samples) : 0, std::memory_order_relaxed);
    outputR.store(outputs > 1 ? peak(output[1], samples) : 0, std::memory_order_relaxed);
    callbackCount.fetch_add(1, std::memory_order_relaxed);
}
void AudioEngine::audioDeviceAboutToStart(juce::AudioIODevice* device) { player.audioDeviceAboutToStart(device); }
void AudioEngine::audioDeviceStopped() {
    const bool interrupted = running.exchange(false);
    player.audioDeviceStopped();
    // JUCE's manager may reopen a default endpoint after hot-unplug. Playback
    // remains disarmed until explicit Start; never pass the graph to that route.
    if (interrupted) {
        const juce::ScopedLock lock(errorLock);
        lastError = juce::String::fromUTF8("Аудиоустройство остановлено. Проверьте источник и выход, затем нажмите Старт.");
    }
}
void AudioEngine::audioDeviceError(const juce::String& error) {
    running.store(false);
    const juce::ScopedLock lock(errorLock); lastError = error;
}

juce::Array<juce::PluginDescription> AudioEngine::scanFile(const juce::File& file) {
    juce::Array<juce::PluginDescription> result;
    if (!file.exists() || !file.hasFileExtension("vst3")) return result;
    juce::AudioPluginFormatManager scanner;
    juce::addDefaultFormatsToManager(scanner);
    for (auto* format : scanner.getFormats()) {
        if (format->getName() != "VST3") continue;
        juce::OwnedArray<juce::PluginDescription> found;
        format->findAllTypesForFile(found, file.getFullPathName());
        for (const auto* description : found) result.add(*description);
    }
    return result;
}

juce::String AudioEngine::vst3SelfTest(const juce::File& file) {
    if (isRunning()) return "VST3 test must not interrupt running audio.";
    if (!file.exists() || !file.hasFileExtension("vst3")) return "VST3 test fixture does not exist.";
    const auto descriptions = scanFile(file);
    if (descriptions.size() != 1) return "VST3 test fixture must expose exactly one plugin.";
    auto document = GraphDocument::create();
    const auto source = document.blocks[0].id, output = document.blocks[1].id;
    Block plugin; plugin.id = document.nextId(); plugin.kind = NodeKind::plugin;
    plugin.name = descriptions[0].name.toStdString(); plugin.pluginXml = descriptions[0].createXml()->toString().toStdString();
    document.blocks.push_back(plugin); document.wires = {{source, plugin.id}, {plugin.id, output}};
    auto render = [this](const GraphDocument& value) -> juce::String {
        const auto error = buildGraph(value, 48000, 256);
        if (error.isNotEmpty()) return error;
        graph.prepareToPlay(48000, 256);
        juce::AudioBuffer<float> buffer(2, 256); juce::MidiBuffer midi;
        bool correct = true;
        for (int block = 0; block < 4; ++block) {
            for (int channel = 0; channel < 2; ++channel)
                for (int frame = 0; frame < 256; ++frame)
                    buffer.setSample(channel, frame, channel == 0 ? 0.25f : -0.125f);
            graph.processBlock(buffer, midi);
            for (int channel = 0; channel < 2; ++channel)
                for (int frame = 0; frame < 256; ++frame) {
                    const float expected = (channel == 0 ? 0.25f : -0.125f) * 0.25f;
                    const float actual = buffer.getSample(channel, frame);
                    correct = correct && std::isfinite(actual) && std::abs(actual - expected) <= 1.0e-6f;
                }
        }
        graph.releaseResources();
        return correct ? juce::String() : "VST3 fixture gain output mismatch.";
    };
    auto error = render(document);
    if (error.isNotEmpty()) { stop(); return "First VST3 render: " + error; }
    captureStates(document);
    if (document.find(plugin.id)->stateBase64.empty()) { stop(); return "VST3 fixture state was not captured."; }
    {
        // Fixture has no custom editor, exercising the generic fallback against
        // a genuinely loaded VST3 processor; destroy it before releasing the node.
        std::unique_ptr<juce::AudioProcessorEditor> editor(createEditor(plugin.id));
        if (editor == nullptr) { stop(); return "VST3 fixture editor could not be created."; }
    }
    stop();
    error = render(document);
    stop();
    return error.isEmpty() ? juce::String() : "Restored VST3 render: " + error;
}

juce::String AudioEngine::offlineSelfTest() {
    if (isRunning()) return "Offline test must not interrupt running audio.";
    auto document = GraphDocument::create();
    auto run = [this](const GraphDocument& value, float expected) -> juce::String {
        const auto error = buildGraph(value, 48000, 256);
        if (error.isNotEmpty()) return error;
        graph.prepareToPlay(48000, 256);
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        for (int channel = 0; channel < 2; ++channel)
            for (int frame = 0; frame < 256; ++frame) buffer.setSample(channel, frame, (channel == 0 ? 0.25f : -0.125f));
        graph.processBlock(buffer, midi);
        for (int channel = 0; channel < 2; ++channel)
            for (int frame = 0; frame < 256; ++frame)
                if (buffer.getSample(channel, frame) != (channel == 0 ? 0.25f : -0.125f) * expected) {
                    graph.releaseResources(); return "Offline graph output mismatch.";
                }
        graph.releaseResources();
        return {};
    };
    const auto source = document.blocks[0].id, output = document.blocks[1].id;
    if (const auto error = run(document, 1); error.isNotEmpty()) return "Pass-through: " + error;
    // A disconnected missing plugin is not part of playback and must not be loaded.
    Block detached; detached.id = document.nextId(); detached.kind = NodeKind::plugin;
    detached.name = "Detached unavailable fixture"; detached.pluginXml = "missing-detached-fixture";
    document.blocks.push_back(detached);
    if (const auto error = run(document, 1); error.isNotEmpty()) return "Detached plugin: " + error;
    document.remove(detached.id);
    Block gain; gain.id = document.nextId(); gain.kind = NodeKind::plugin; gain.name = "Gain"; gain.pluginXml = "builtin:gain";
    document.blocks.push_back(gain); document.wires = {{source, gain.id}, {gain.id, output}};
    if (const auto error = run(document, 0.5f); error.isNotEmpty()) return "Gain: " + error;
    if (auto* node = graph.getNodeForId(Graph::NodeID(gain.id)))
        node->getProcessor()->getParameters()[0]->setValueNotifyingHost(0.125f); // Gain 0.25 in range 0..2.
    captureStates(document);
    if (document.find(gain.id)->stateBase64.empty()) return "Gain state was not captured.";
    if (const auto error = run(document, 0.25f); error.isNotEmpty()) return "State round-trip: " + error;
    document.find(gain.id)->stateBase64.clear();
    document.find(gain.id)->bypass = true;
    if (const auto error = run(document, 1); error.isNotEmpty()) return "Bypass: " + error;
    document.find(gain.id)->bypass = false;
    auto second = gain; second.id = document.nextId(); document.blocks.push_back(second);
    document.wires.push_back({source, second.id}); document.wires.push_back({second.id, output});
    if (const auto error = run(document, 1); error.isNotEmpty()) return "Parallel sum: " + error;
    const auto error = buildGraph(document, 48000, 256);
    if (error.isNotEmpty()) return error;
    graph.prepareToPlay(48000, 256);
    juce::AudioBuffer<float> silence(2, 256); silence.clear(); juce::MidiBuffer midi;
    graph.processBlock(silence, midi);
    const bool silent = silence.getMagnitude(0, 256) == 0;
    graph.releaseResources(); graph.clear();
    return silent ? juce::String() : "Silent input produced nonzero output.";
}
}
