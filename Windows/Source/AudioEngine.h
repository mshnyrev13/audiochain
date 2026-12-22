#pragma once
#include "GraphDocument.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <memory>

namespace audiochain {
struct EngineMetrics {
    float inputLeft = -100, inputRight = -100, outputLeft = -100, outputRight = -100;
    double audioLoad = 0, sampleRate = 0, inputLatencyMs = 0, outputLatencyMs = 0;
    int bufferSize = 0;
    std::uint64_t callbacks = 0;
    juce::String error;
};
class AudioEngine final : private juce::AudioIODeviceCallback {
public:
    AudioEngine();
    ~AudioEngine() override;
    juce::AudioDeviceManager& deviceManager() { return devices; }
    juce::String start(const GraphDocument&);
    void stop();
    juce::String prepareEditors(const GraphDocument&);
    bool isRunning() const { return running.load(); }
    void setBypass(NodeId, bool);
    void captureStates(GraphDocument&);
    juce::AudioProcessorEditor* createEditor(NodeId);
    EngineMetrics metrics() const;
    juce::String offlineSelfTest();
    juce::String vst3SelfTest(const juce::File&);
    static juce::Array<juce::PluginDescription> scanFile(const juce::File&);
private:
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const*, int, int, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(juce::AudioIODevice*) override;
    void audioDeviceStopped() override;
    void audioDeviceError(const juce::String&) override;
    juce::String buildGraph(const GraphDocument&, double rate, int frames, bool activeOnly = true);
    juce::AudioDeviceManager devices;
    juce::AudioPluginFormatManager formats;
    class StereoGraph final : public juce::AudioProcessorGraph {
        bool isBusesLayoutSupported(const BusesLayout& layout) const override {
            return layout.getMainInputChannels() == 2 && layout.getMainOutputChannels() == 2;
        }
    };
    StereoGraph graph;
    juce::AudioProcessorPlayer player;
    std::atomic<bool> running {false};
    std::atomic<float> inputL {0}, inputR {0}, outputL {0}, outputR {0};
    std::atomic<std::uint64_t> callbackCount {0};
    mutable juce::CriticalSection errorLock;
    juce::String lastError;
};
}
