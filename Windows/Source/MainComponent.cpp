#include "MainComponent.h"
#include <algorithm>
#include <cmath>

namespace audiochain {
namespace {
const juce::Colour background {0xff111519}, surface {0xff1d242a}, border {0xff354047}, accent {0xff16cbb8}, text {0xffe6edf0}, dim {0xff929fa7};
constexpr float cardWidth = 158.0f;
float cardHeight(const Block& block) { return block.kind == NodeKind::plugin ? 68.0f : 116.0f; }
juce::String title(const Block& b) { return juce::String::fromUTF8(b.name.c_str()); }
juce::String dbText(float db) { return !std::isfinite(db) || db <= -99.0f ? juce::String::fromUTF8("−∞") : juce::String(db, 1); }
juce::Point<float> inlet(const Block& b) { return {b.x, b.y + 17}; }
juce::Point<float> outlet(const Block& b) { return {b.x + cardWidth, b.y + 17}; }
juce::Path cable(const Block& a, const Block& b) {
    auto from = outlet(a), to = inlet(b); auto distance = juce::jmax(32.0f, std::abs(to.x - from.x) * .45f);
    juce::Path p; p.startNewSubPath(from); p.cubicTo(from.x + distance, from.y, to.x - distance, to.y, to.x, to.y); return p;
}
class SettingsPanel final : public juce::Component {
public:
    SettingsPanel(GraphDocument current, juce::AudioDeviceManager& manager, std::function<void(GraphDocument)> accept)
        : candidate(std::move(current)), devices(manager), apply(std::move(accept)) {
        setSize(550, 376);
        heading.setText(juce::String::fromUTF8("Источник и выход"), juce::dontSendNotification); heading.setFont(juce::Font(juce::FontOptions(18.0f)));
        note.setText(juce::String::fromUTF8("Для звука системы: приложение → виртуальный кабель → AudioChain → наушники/карта. В Windows выберите CABLE Input для приложения и CABLE Output здесь. «Прослушивать» у кабеля выключите. Стоп останавливает AudioChain; маршрут Windows остаётся выбранным вами."), juce::dontSendNotification);
        note.setColour(juce::Label::textColourId, dim); note.setFont(juce::Font(juce::FontOptions(12.0f))); note.setJustificationType(juce::Justification::topLeft);
        for (auto* component : std::initializer_list<juce::Component*>{&heading, &note, &type, &input, &output, &rate, &buffer, &applyButton, &cancelButton}) addAndMakeVisible(component);
        type.setTextWhenNothingSelected(juce::String::fromUTF8("Аудиосистема")); input.setTextWhenNothingSelected(juce::String::fromUTF8("Выберите вход")); output.setTextWhenNothingSelected(juce::String::fromUTF8("Выберите выход"));
        int index = 1;
        for (auto* t : devices.getAvailableDeviceTypes()) { type.addItem(t->getTypeName(), index); if (t->getTypeName().toStdString() == candidate.deviceType) type.setSelectedId(index, juce::dontSendNotification); ++index; }
        if (type.getSelectedId() == 0 && type.getNumItems() > 0) type.setSelectedItemIndex(0, juce::dontSendNotification);
        type.onChange = [this] { updateDevices(); }; updateDevices();
        for (auto value : {44100, 48000, 88200, 96000, 176400, 192000}) rate.addItem(juce::String(value) + " Hz", value);
        rate.setSelectedId(static_cast<int>(candidate.sampleRate), juce::dontSendNotification);
        for (auto value : {128, 256, 512, 1024, 2048}) buffer.addItem(juce::String(value) + juce::String::fromUTF8(" кадров"), value);
        buffer.setSelectedId(candidate.bufferSize, juce::dontSendNotification);
        applyButton.onClick = [this] {
            if (input.getSelectedId() == 0 || output.getSelectedId() == 0 || rate.getSelectedId() == 0 || buffer.getSelectedId() == 0) {
                note.setText(juce::String::fromUTF8("Выберите вход, выход, частоту и размер буфера. Недоступные сохранённые устройства не заменяются автоматически."), juce::dontSendNotification); return;
            }
            candidate.deviceType = type.getText().toStdString(); candidate.inputDevice = input.getText().toStdString(); candidate.outputDevice = output.getText().toStdString();
            candidate.sampleRate = rate.getSelectedId(); candidate.bufferSize = buffer.getSelectedId(); apply(candidate);
            if (auto* dialog = findParentComponentOfClass<juce::DialogWindow>()) dialog->exitModalState(1);
        };
        cancelButton.onClick = [this] { if (auto* dialog = findParentComponentOfClass<juce::DialogWindow>()) dialog->exitModalState(0); };
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(surface); g.setColour(dim); g.setFont(juce::Font(juce::FontOptions(12.0f)));
        for (const auto& pair : std::initializer_list<std::pair<juce::String, int>>{{juce::String::fromUTF8("Аудиосистема"), 47}, {juce::String::fromUTF8("Источник"), 86}, {juce::String::fromUTF8("Выход"), 125}, {juce::String::fromUTF8("Формат"), 164}}) g.drawText(pair.first, 18, pair.second, 100, 26, juce::Justification::centredLeft);
    }
    void resized() override {
        heading.setBounds(18, 12, 510, 28); type.setBounds(125, 47, 405, 28); input.setBounds(125, 86, 405, 28); output.setBounds(125, 125, 405, 28);
        rate.setBounds(125, 164, 195, 28); buffer.setBounds(330, 164, 200, 28); note.setBounds(18, 213, 512, 104);
        cancelButton.setBounds(318, 331, 100, 28); applyButton.setBounds(428, 331, 102, 28);
    }
private:
    void updateDevices() {
        input.clear(juce::dontSendNotification); output.clear(juce::dontSendNotification);
        for (auto* t : devices.getAvailableDeviceTypes()) if (t->getTypeName() == type.getText()) {
            t->scanForDevices();
            int id = 1; for (const auto& name : t->getDeviceNames(true)) { input.addItem(name, id); if (name.toStdString() == candidate.inputDevice) input.setSelectedId(id, juce::dontSendNotification); ++id; }
            id = 1; for (const auto& name : t->getDeviceNames(false)) { output.addItem(name, id); if (name.toStdString() == candidate.outputDevice) output.setSelectedId(id, juce::dontSendNotification); ++id; }
        }
    }
    GraphDocument candidate; juce::AudioDeviceManager& devices; std::function<void(GraphDocument)> apply;
    juce::Label heading, note; juce::ComboBox type, input, output, rate, buffer;
    juce::TextButton applyButton {juce::String::fromUTF8("Применить")}, cancelButton {juce::String::fromUTF8("Отмена")};
};
}

class MainComponent::EditorWindow final : public juce::DocumentWindow {
public:
    EditorWindow(NodeId idIn, const juce::String& name, juce::AudioProcessorEditor* editor)
        : DocumentWindow(name, surface, closeButton), id(idIn) {
        setUsingNativeTitleBar(true); setContentOwned(editor, true); setResizable(editor->isResizable(), false); centreWithSize(getWidth(), getHeight()); setVisible(true);
    }
    void closeButtonPressed() override { setVisible(false); }
    NodeId id;
};

class MainComponent::Canvas final : public juce::Component {
public:
    explicit Canvas(MainComponent& ownerIn) : owner(ownerIn) { setWantsKeyboardFocus(true); setMouseCursor(juce::MouseCursor::NormalCursor); }
    void paint(juce::Graphics& g) override {
        g.fillAll(background); g.addTransform(juce::AffineTransform::scale(owner.zoom));
        g.setColour(juce::Colour(0xff273037));
        // A long graph may span hundreds of thousands of logical pixels.
        // Draw only the visible grid rather than traversing its full area.
        const auto clip = g.getClipBounds().toFloat();
        const auto firstX = std::floor((clip.getX() - 12) / 24) * 24 + 12;
        const auto firstY = std::floor((clip.getY() - 12) / 24) * 24 + 12;
        for (float x = firstX; x <= clip.getRight(); x += 24)
            for (float y = firstY; y <= clip.getBottom(); y += 24) g.fillRect(x, y, 1.0f, 1.0f);
        for (const auto& wire : owner.document.wires) if (auto* a = owner.document.find(wire.from)) if (auto* b = owner.document.find(wire.to)) {
            g.setColour(owner.selectedWire && *owner.selectedWire == wire ? text : accent.withAlpha(owner.engine.isRunning() ? .9f : .55f)); g.strokePath(cable(*a, *b), juce::PathStrokeType(2));
            const auto tip = inlet(*b); juce::Path arrow; arrow.addTriangle(tip.x - 9, tip.y - 4, tip.x - 9, tip.y + 4, tip.x - 3, tip.y); g.fillPath(arrow);
        }
        for (const auto& b : owner.document.blocks) drawBlock(g, b);
        if (owner.pendingPort) if (auto* b = owner.document.find(*owner.pendingPort)) {
            g.setColour(accent); g.setFont(juce::Font(juce::FontOptions(12.0f))); g.drawText(juce::String::fromUTF8("Выберите вход блока · Esc — отмена"), static_cast<int>(b->x), static_cast<int>(b->y + cardHeight(*b) + 10), 280, 20, juce::Justification::left);
        }
    }
    void drawBlock(juce::Graphics& g, const Block& b) {
        auto rect = juce::Rectangle<float>(b.x, b.y, cardWidth, cardHeight(b));
        g.setColour(surface); g.fillRoundedRectangle(rect, 9); g.setColour(owner.selected == b.id ? accent : border); g.drawRoundedRectangle(rect, 9, owner.selected == b.id ? 1.6f : 1.0f);
        g.setColour(b.bypass ? dim : text); g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawFittedText(title(b), static_cast<int>(b.x + 12), static_cast<int>(b.y + 7), 112, 22, juce::Justification::centredLeft, 1);
        g.setColour(dim); g.setFont(juce::Font(juce::FontOptions(11.0f))); g.drawText(juce::String::fromUTF8("⚙"), static_cast<int>(b.x + 132), static_cast<int>(b.y + 7), 19, 20, juce::Justification::centred);
        if (b.kind != NodeKind::source && !b.generator) { g.setColour(accent); g.fillEllipse(b.x - 5, b.y + 12, 10, 10); }
        if (b.kind != NodeKind::output) { g.setColour(owner.pendingPort == b.id ? text : accent); g.fillEllipse(b.x + cardWidth - 5, b.y + 12, 10, 10); }
        g.setColour(dim); g.setFont(juce::Font(juce::FontOptions(10.0f)));
        if (b.kind == NodeKind::plugin) {
            g.drawText("#" + juce::String(b.id) + (b.bypass ? juce::String::fromUTF8(" · В обходе") : juce::String::fromUTF8(" · VST3")), static_cast<int>(b.x + 12), static_cast<int>(b.y + 39), 112, 17, juce::Justification::left);
            auto power = juce::Rectangle<float>(b.x + 132, b.y + 40, 16, 16); g.setColour(b.bypass ? dim : accent); g.drawEllipse(power, 1.4f); g.drawVerticalLine(static_cast<int>(power.getCentreX()), power.getY() - 2, power.getY() + 6);
        } else {
            const bool input = b.kind == NodeKind::source;
            const auto& device = input ? owner.document.inputDevice : owner.document.outputDevice;
            g.drawFittedText(device.empty() ? (input ? juce::String::fromUTF8("Выберите аудиовход") : juce::String::fromUTF8("Выберите выход")) : juce::String::fromUTF8(device.c_str()), static_cast<int>(b.x + 10), static_cast<int>(b.y + 29), 138, 18, juce::Justification::left, 1);
            drawMeter(g, b.x + 10, b.y + 56, input ? owner.latest.inputLeft : owner.latest.outputLeft, "L");
            drawMeter(g, b.x + 10, b.y + 73, input ? owner.latest.inputRight : owner.latest.outputRight, "R");
            const auto latency = input ? owner.latest.inputLatencyMs : owner.latest.outputLatencyMs;
            g.setColour(dim); g.drawText(owner.engine.isRunning() ? juce::String::fromUTF8("Задержка: ") + juce::String(latency, 1) + juce::String::fromUTF8(" мс") : juce::String::fromUTF8("Задержка: —"), static_cast<int>(b.x + 10), static_cast<int>(b.y + 94), 138, 16, juce::Justification::left);
        }
    }
    static void drawMeter(juce::Graphics& g, float x, float y, float db, const juce::String& channel) {
        g.setFont(juce::Font(juce::FontOptions(9.0f))); g.setColour(dim); g.drawText(channel, static_cast<int>(x), static_cast<int>(y), 10, 12, juce::Justification::left);
        g.setColour(background); g.fillRoundedRectangle(x + 13, y + 3, 73, 7, 3);
        const auto level = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f); g.setColour(db >= 0 ? juce::Colours::orange : accent); g.fillRoundedRectangle(x + 13, y + 3, 73 * level, 7, 3);
        g.setColour(dim); g.drawText(dbText(db) + " dBFS", static_cast<int>(x + 89), static_cast<int>(y), 51, 12, juce::Justification::right);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        grabKeyboardFocus(); const auto p = e.position / owner.zoom;
        if (e.mods.isPopupMenu()) { owner.pendingPort.reset(); owner.selectedWire.reset(); repaint(); return; }
        for (auto it = owner.document.blocks.rbegin(); it != owner.document.blocks.rend(); ++it) {
            auto& b = *it;
            if (b.kind != NodeKind::output && p.getDistanceFrom(outlet(b)) < 11) {
                if (!owner.editingAllowed()) return; owner.selected = b.id; owner.selectedWire.reset(); owner.pendingPort = b.id; owner.status = juce::String::fromUTF8("Нажмите вход следующего блока."); owner.refresh(); return;
            }
            if (b.kind != NodeKind::source && !b.generator && p.getDistanceFrom(inlet(b)) < 11 && owner.pendingPort) {
                if (!owner.editingAllowed()) return; owner.engine.captureStates(owner.document); std::string error; auto next = owner.document;
                if (next.connect(*owner.pendingPort, b.id, error)) { owner.remember(); owner.document = std::move(next); owner.pendingPort.reset(); owner.changed(); }
                else { owner.status = juce::String::fromUTF8(error.c_str()); owner.refresh(); } return;
            }
            if (juce::Rectangle<float>(b.x, b.y, cardWidth, cardHeight(b)).contains(p)) {
                owner.selected = b.id; owner.selectedWire.reset();
                if (p.x > b.x + 129 && p.y < b.y + 32) { owner.openBlock(b.id); owner.refresh(); return; }
                if (b.kind == NodeKind::plugin && p.x > b.x + 129 && p.y > b.y + 34) {
                    owner.remember(); b.bypass = !b.bypass; owner.engine.setBypass(b.id, b.bypass); owner.changed(); return;
                }
                if (owner.editingAllowed()) { owner.engine.captureStates(owner.document); dragId = b.id; dragOffset = p - juce::Point<float>(b.x, b.y); dragBefore = owner.document; }
                owner.refresh(); return;
            }
        }
        for (const auto& wire : owner.document.wires) if (auto* a = owner.document.find(wire.from)) if (auto* b = owner.document.find(wire.to)) {
            juce::Path hit; juce::PathStrokeType(13.0f).createStrokedPath(hit, cable(*a, *b));
            if (hit.contains(p)) { owner.selectedWire = wire; owner.selected.reset(); owner.pendingPort.reset(); owner.refresh(); return; }
        }
        owner.selected.reset(); owner.selectedWire.reset(); owner.pendingPort.reset(); owner.refresh();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (!dragId || !owner.editingAllowed()) return;
        if (auto* b = owner.document.find(*dragId)) { auto p = e.position / owner.zoom - dragOffset; b->x = juce::jmax(16.0f, p.x); b->y = juce::jmax(40.0f, p.y); owner.refresh(); }
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (dragId && dragBefore) if (auto* before = dragBefore->find(*dragId)) if (auto* after = owner.document.find(*dragId)) if (before->x != after->x || before->y != after->y) {
            owner.past.push_back(std::move(*dragBefore)); if (owner.past.size() > 50) owner.past.erase(owner.past.begin()); owner.future.clear(); owner.changed();
        }
        dragId.reset(); dragBefore.reset();
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override {
        auto p = e.position / owner.zoom;
        for (const auto& b : owner.document.blocks) if (juce::Rectangle<float>(b.x, b.y, cardWidth, cardHeight(b)).contains(p)) { owner.openBlock(b.id); return; }
    }
    bool keyPressed(const juce::KeyPress& k) override { return owner.keyPressed(k); }
private:
    MainComponent& owner; std::optional<NodeId> dragId; std::optional<GraphDocument> dragBefore; juce::Point<float> dragOffset;
};

MainComponent::MainComponent(bool restoreLast, juce::File sessionFileOverride)
    : persistent(restoreLast), sessionFile(sessionFileOverride == juce::File() ? defaultSessionFile() : std::move(sessionFileOverride)) {
    setWantsKeyboardFocus(true);
    if (persistent && sessionFile.existsAsFile()) {
        auto result = loadSession(sessionFile, document); restoreFailed = result.failed();
        status = result.wasOk() ? juce::String::fromUTF8("Открыта последняя цепочка. Аудио остановлено.") : result.getErrorMessage() + juce::String::fromUTF8(" Автосохранение отключено: откройте корректную схему или сохраните её явно.");
    }
    canvas = std::make_unique<Canvas>(*this); viewport.setViewedComponent(canvas.get(), false); viewport.setScrollBarsShown(true, true); addAndMakeVisible(viewport);
    for (auto* button : {&addButton, &gainButton, &openButton, &saveButton, &undoButton, &redoButton, &deleteButton, &arrangeButton, &startButton, &minusButton, &plusButton}) {
        addAndMakeVisible(button); button->setColour(juce::TextButton::buttonColourId, surface); button->setColour(juce::TextButton::textColourOffId, text);
    }
    startButton.setColour(juce::TextButton::buttonColourId, accent); startButton.setColour(juce::TextButton::textColourOffId, background);
    addButton.setTooltip(juce::String::fromUTF8("Добавить установленный VST3 из файла/папки .vst3")); arrangeButton.setTooltip(juce::String::fromUTF8("Выровнять: источник → плагины → выход")); deleteButton.setTooltip(juce::String::fromUTF8("Удалить выделенный плагин или провод · Delete")); undoButton.setTooltip(juce::String::fromUTF8("Отменить · Ctrl+Z")); redoButton.setTooltip(juce::String::fromUTF8("Повторить · Ctrl+Y"));
    addButton.onClick = [this] { choosePlugin(); }; gainButton.onClick = [this] { addGain(); }; openButton.onClick = [this] { chooseSession(false); }; saveButton.onClick = [this] { chooseSession(true); };
    undoButton.onClick = [this] { undo(false); }; redoButton.onClick = [this] { undo(true); }; deleteButton.onClick = [this] { removeSelected(); }; arrangeButton.onClick = [this] { arrange(); }; startButton.onClick = [this] { startStop(); };
    minusButton.onClick = [this] { setZoom(juce::jmax(.5f, zoom - .125f)); }; plusButton.onClick = [this] { setZoom(juce::jmin(1.5f, zoom + .125f)); };
    search.setTextToShowWhenEmpty(juce::String::fromUTF8("Найти блок / #номер"), dim); search.setColour(juce::TextEditor::backgroundColourId, background); search.setColour(juce::TextEditor::textColourId, text); search.onReturnKey = [this] { centreSearch(); }; addAndMakeVisible(search);
    statusLabel.setColour(juce::Label::textColourId, dim); statusLabel.setFont(juce::Font(juce::FontOptions(11.0f))); addAndMakeVisible(statusLabel); zoomLabel.setColour(juce::Label::textColourId, dim); zoomLabel.setJustificationType(juce::Justification::centred); addAndMakeVisible(zoomLabel);
    setSize(1040, 620); refresh(); startTimerHz(15);
}
MainComponent::~MainComponent() {
    stopTimer(); if (scanning) scanner.kill(); scanOutput.deleteFile(); if (settingsDialog != nullptr) delete settingsDialog.getComponent(); engine.captureStates(document); closeEditors(); persist(); engine.stop(); viewport.setViewedComponent(nullptr, false);
}
void MainComponent::paint(juce::Graphics& g) { g.fillAll(surface); g.setColour(border); g.drawHorizontalLine(46, 0, static_cast<float>(getWidth())); }
void MainComponent::resized() {
    int x = 10; for (auto* button : {&addButton, &gainButton, &openButton, &saveButton}) { button->setBounds(x, 9, 78, 28); x += 84; }
    undoButton.setBounds(x, 9, 30, 28); x += 34; redoButton.setBounds(x, 9, 30, 28);
    deleteButton.setBounds(214, 55, 70, 26); arrangeButton.setBounds(294, 55, 90, 26);
    startButton.setBounds(getWidth() - 95, 9, 85, 28); search.setBounds(10, 55, 190, 26); minusButton.setBounds(getWidth() - 132, 55, 28, 26); zoomLabel.setBounds(getWidth() - 104, 55, 56, 26); plusButton.setBounds(getWidth() - 42, 55, 28, 26);
    viewport.setBounds(0, 90, getWidth(), getHeight() - 124); statusLabel.setBounds(8, getHeight() - 30, getWidth() - 16, 24); refresh();
}
void MainComponent::remember() { engine.captureStates(document); if (!engine.isRunning()) { closeEditors(); engine.stop(); editorsPrepared = false; } past.push_back(document); if (past.size() > 50) past.erase(past.begin()); future.clear(); }
void MainComponent::changed() { refresh(); persist(); }
void MainComponent::refresh() {
    if (canvas == nullptr) return;
    const bool edit = editingAllowed(); addButton.setEnabled(edit); gainButton.setEnabled(edit); openButton.setEnabled(edit); arrangeButton.setEnabled(edit); deleteButton.setEnabled(edit && (selected || selectedWire));
    undoButton.setEnabled(edit && !past.empty()); redoButton.setEnabled(edit && !future.empty()); startButton.setEnabled(!scanning); startButton.setButtonText(engine.isRunning() ? juce::String::fromUTF8("Стоп") : juce::String::fromUTF8("Старт"));
    float w = static_cast<float>(juce::jmax(600, viewport.getWidth())), h = static_cast<float>(juce::jmax(280, viewport.getHeight()));
    for (const auto& b : document.blocks) { w = juce::jmax(w, (b.x + cardWidth + 180) * zoom); h = juce::jmax(h, (b.y + cardHeight(b) + 100) * zoom); }
    canvas->setSize(static_cast<int>(std::ceil(w)), static_cast<int>(std::ceil(h))); canvas->repaint(); zoomLabel.setText(juce::String(static_cast<int>(std::round(zoom * 100))) + "%", juce::dontSendNotification);
    const auto suffix = engine.isRunning() ? "  |  " + juce::String(latest.sampleRate, 0) + juce::String::fromUTF8(" Hz · ") + juce::String(latest.bufferSize) + juce::String::fromUTF8(" кадров · Audio ") + juce::String(latest.audioLoad * 100, 1) + juce::String::fromUTF8("% · ") + juce::String(static_cast<juce::int64>(latest.callbacks)) + " callbacks" : juce::String();
    statusLabel.setText(status + suffix, juce::dontSendNotification);
}
void MainComponent::setZoom(float next) {
    if (next == zoom) return;
    const auto centre = (viewport.getViewPosition().toFloat() + juce::Point<float>(viewport.getViewWidth() * .5f, viewport.getViewHeight() * .5f)) / zoom;
    zoom = next; refresh();
    viewport.setViewPosition(juce::jmax(0, static_cast<int>(centre.x * zoom - viewport.getViewWidth() * .5f)), juce::jmax(0, static_cast<int>(centre.y * zoom - viewport.getViewHeight() * .5f)));
}
void MainComponent::timerCallback() {
    if (!engine.isRunning() && !scanning && startButton.getButtonText() != juce::String::fromUTF8("Стоп")) return;
    latest = engine.metrics();
    if (latest.error.isNotEmpty()) status = latest.error;
    if (scanning && !scanner.isRunning()) completeScan();
    else if (scanning && juce::Time::getMillisecondCounter() - scanStarted > 30000) { scanner.kill(); scanning = false; scanOutput.deleteFile(); status = juce::String::fromUTF8("VST3 не ответил за 30 секунд. Сканирование остановлено."); }
    refresh();
}
void MainComponent::undo(bool redo) {
    if (!editingAllowed()) return; auto& from = redo ? future : past; auto& to = redo ? past : future; if (from.empty()) return;
    engine.captureStates(document); closeEditors(); engine.stop(); editorsPrepared = false; to.push_back(document); document = std::move(from.back()); from.pop_back(); selected.reset(); selectedWire.reset(); pendingPort.reset(); changed();
}
void MainComponent::removeSelected() {
    if (!editingAllowed()) return;
    if (selectedWire) { remember(); document.disconnect(selectedWire->from, selectedWire->to); selectedWire.reset(); changed(); }
    else if (selected) if (auto* b = document.find(*selected)) if (b->kind == NodeKind::plugin) { closeEditors(); remember(); document.remove(*selected); selected.reset(); changed(); }
}
void MainComponent::addGain() {
    if (!editingAllowed()) return; if (document.blocks.size() >= 4096 || document.nextId() == 0) { status = juce::String::fromUTF8("Достигнут предел размера схемы."); refresh(); return; } closeEditors(); remember(); Block b; b.id = document.nextId(); b.name = "Gain"; b.kind = NodeKind::plugin; b.pluginXml = "builtin:gain"; b.x = 24; b.y = 90; for (const auto& existing : document.blocks) b.x = juce::jmax(b.x, existing.x + cardWidth + 48); document.blocks.push_back(b); selected = b.id; status = juce::String::fromUTF8("Gain добавлен. Соедините его порты вручную."); changed();
}
void MainComponent::choosePlugin() {
    if (!editingAllowed()) return;
    chooser = std::make_unique<juce::FileChooser>(juce::String::fromUTF8("Добавить VST3"), juce::File::getSpecialLocation(juce::File::globalApplicationsDirectory).getChildFile("Common Files/VST3"), "*.vst3");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories, [safe = juce::Component::SafePointer<MainComponent>(this)](const juce::FileChooser& result) {
        if (safe == nullptr) return; const auto file = result.getResult(); if (!file.exists() || !file.hasFileExtension("vst3") || !safe->editingAllowed()) return;
        safe->scanOutput = juce::File::createTempFile(".audiochain-vst3-scan.json"); safe->scanOutput.deleteFile();
        juce::StringArray args {juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName(), "--scan-vst3", file.getFullPathName(), "--scan-output", safe->scanOutput.getFullPathName()};
        if (!safe->scanner.start(args, 0)) { safe->status = juce::String::fromUTF8("Не удалось запустить отдельный сканер VST3."); safe->refresh(); return; }
        safe->scanning = true; safe->scanStarted = juce::Time::getMillisecondCounter(); safe->status = juce::String::fromUTF8("Проверяю VST3 в отдельном процессе…"); safe->refresh();
    });
}
void MainComponent::completeScan() {
    scanning = false; const auto exitCode = scanner.getExitCode();
    if (!scanOutput.existsAsFile() || scanOutput.getSize() > 1024 * 1024) { scanOutput.deleteFile(); status = juce::String::fromUTF8("Сканер VST3 не вернул ограниченное описание плагина."); refresh(); return; }
    const auto raw = scanOutput.loadFileAsString(); scanOutput.deleteFile();
    juce::var parsed; const auto parse = juce::JSON::parse(raw, parsed);
    if (exitCode != 0 || parse.failed() || !parsed.isArray() || parsed.size() == 0 || parsed.size() > 256) { status = juce::String::fromUTF8("VST3 не загрузился или не содержит поддерживаемых плагинов. Основной процесс продолжает работать."); refresh(); return; }
    juce::Array<juce::PluginDescription> choices;
    for (const auto& value : *parsed.getArray()) if (value.isString()) if (auto xml = juce::parseXML(value.toString())) { juce::PluginDescription d; if (d.loadFromXml(*xml)) choices.add(d); }
    if (choices.isEmpty()) { status = juce::String::fromUTF8("Сканер вернул некорректное описание VST3."); refresh(); return; }
    if (choices.size() == 1) { addDescription(choices[0]); return; }
    juce::PopupMenu menu; int id = 1; for (const auto& d : choices) menu.addItem(id++, d.name);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&addButton), [safe = juce::Component::SafePointer<MainComponent>(this), choices](int picked) { if (safe != nullptr && picked > 0 && picked <= choices.size()) safe->addDescription(choices[picked - 1]); });
}
void MainComponent::addDescription(const juce::PluginDescription& description) {
    if (!editingAllowed()) return; if (document.blocks.size() >= 4096 || document.nextId() == 0) { status = juce::String::fromUTF8("Достигнут предел размера схемы."); refresh(); return; } closeEditors(); remember(); Block b; b.id = document.nextId(); b.kind = NodeKind::plugin; b.name = description.name.toStdString(); b.generator = description.numInputChannels == 0; b.pluginXml = description.createXml()->toString().toStdString(); b.x = 24; b.y = 90; for (const auto& existing : document.blocks) b.x = juce::jmax(b.x, existing.x + cardWidth + 48); document.blocks.push_back(b); selected = b.id; status = juce::String::fromUTF8("VST3 добавлен. Соедините блоки вручную."); changed();
}
void MainComponent::chooseSession(bool save) {
    if (!save && !editingAllowed()) return;
    chooser = std::make_unique<juce::FileChooser>(save ? juce::String::fromUTF8("Сохранить цепочку Windows") : juce::String::fromUTF8("Открыть цепочку Windows"), sessionFile, "*.audiochain-win.json");
    chooser->launchAsync((save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode) | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<MainComponent>(this), save](const juce::FileChooser& result) {
        if (safe == nullptr) return; auto file = result.getResult(); if (file == juce::File()) return;
        if (save) {
            safe->engine.captureStates(safe->document);
            if (!file.getFileName().endsWithIgnoreCase(".audiochain-win.json")) {
                auto suffixed = file.getSiblingFile(file.getFileName() + ".audiochain-win.json");
                if (suffixed.exists()) { safe->status = juce::String::fromUTF8("Файл с добавленным расширением уже существует. Выберите полное имя .audiochain-win.json, чтобы подтвердить замену."); safe->refresh(); return; }
                file = std::move(suffixed);
            }
            auto r = saveSession(safe->document, file);
            if (r.wasOk()) safe->restoreFailed = false;
            safe->status = r.wasOk() ? juce::String::fromUTF8("Цепочка сохранена.") : r.getErrorMessage();
        }
        else if (safe->editingAllowed()) { GraphDocument next; auto r = loadSession(file, next); if (r.wasOk()) { safe->closeEditors(); safe->remember(); safe->document = std::move(next); safe->selected.reset(); safe->selectedWire.reset(); safe->pendingPort.reset(); safe->restoreFailed = false; safe->status = juce::String::fromUTF8("Цепочка открыта. Аудио остановлено."); safe->persist(); } else safe->status = r.getErrorMessage(); }
        safe->refresh();
    });
}
void MainComponent::startStop() {
    if (scanning) return; engine.captureStates(document); closeEditors(); editorsPrepared = false;
    if (engine.isRunning()) { engine.captureStates(document); engine.stop(); status = juce::String::fromUTF8("Остановлено. Маршрут Windows остаётся выбранным вами."); persist(); }
    else { pendingPort.reset(); const auto error = engine.start(document); status = error.isEmpty() ? juce::String::fromUTF8("Цепочка работает") : error; }
    refresh();
}
void MainComponent::closeEditors() { editors.clear(); }
void MainComponent::openBlock(NodeId id) {
    auto* b = document.find(id); if (b == nullptr) return; if (b->kind != NodeKind::plugin) { settings(id); return; }
    for (auto& window : editors) if (window->id == id) { window->setVisible(true); window->toFront(true); return; }
    if (!engine.isRunning() && !editorsPrepared) {
        engine.captureStates(document); closeEditors(); const auto error = engine.prepareEditors(document);
        if (error.isNotEmpty()) { status = error; refresh(); return; }
        editorsPrepared = true;
    }
    if (auto* editor = engine.createEditor(id)) { editors.push_back(std::make_unique<EditorWindow>(id, title(*b), editor)); return; }
    status = juce::String::fromUTF8("Не удалось открыть редактор этого VST3."); refresh();
}
void MainComponent::settings(NodeId) {
    if (!editingAllowed()) { status = juce::String::fromUTF8("Нажмите Стоп для изменения аудиоустройств."); refresh(); return; }
    if (settingsDialog != nullptr) { settingsDialog->toFront(true); return; }
    juce::DialogWindow::LaunchOptions options; options.dialogTitle = juce::String::fromUTF8("AudioChain · аудиоустройства"); options.dialogBackgroundColour = surface; options.escapeKeyTriggersCloseButton = true; options.useNativeTitleBar = true; options.resizable = false;
    options.content.setOwned(new SettingsPanel(document, engine.deviceManager(), [safe = juce::Component::SafePointer<MainComponent>(this)](GraphDocument next) { if (safe == nullptr || !safe->editingAllowed()) return; safe->closeEditors(); safe->remember(); safe->document.deviceType = next.deviceType; safe->document.inputDevice = next.inputDevice; safe->document.outputDevice = next.outputDevice; safe->document.sampleRate = next.sampleRate; safe->document.bufferSize = next.bufferSize; safe->status = juce::String::fromUTF8("Устройства выбраны. Нажмите Старт."); safe->changed(); })); settingsDialog = options.launchAsync();
}
void MainComponent::arrange() {
    if (!editingAllowed()) return; remember(); float x = 24;
    for (auto kind : {NodeKind::source, NodeKind::plugin, NodeKind::output})
        for (auto& b : document.blocks) if (b.kind == kind) { b.x = x; b.y = 80; x += cardWidth + 48; }
    changed();
}
void MainComponent::centreSearch() {
    const auto query = search.getText().trim(); if (query.isEmpty()) return;
    const auto found = std::find_if(document.blocks.begin(), document.blocks.end(), [&](const Block& b) { return query.startsWithChar('#') ? juce::String(b.id) == query.substring(1) : title(b).containsIgnoreCase(query); });
    if (found == document.blocks.end()) { status = juce::String::fromUTF8("Блок не найден."); refresh(); return; }
    selected = found->id; selectedWire.reset(); viewport.setViewPosition(juce::jmax(0, static_cast<int>((found->x + cardWidth / 2) * zoom - viewport.getWidth() / 2)), juce::jmax(0, static_cast<int>((found->y + cardHeight(*found) / 2) * zoom - viewport.getHeight() / 2))); status = juce::String::fromUTF8("Блок #") + juce::String(found->id) + juce::String::fromUTF8(" · ") + title(*found); refresh();
}
void MainComponent::persist() { if (!persistent || restoreFailed) return; engine.captureStates(document); const auto result = saveSession(document, sessionFile); if (result.failed()) status = result.getErrorMessage(); }
bool MainComponent::keyPressed(const juce::KeyPress& k) {
    if (k.getKeyCode() == juce::KeyPress::escapeKey) { pendingPort.reset(); selectedWire.reset(); refresh(); return true; }
    if (k.getKeyCode() == juce::KeyPress::deleteKey || k.getKeyCode() == juce::KeyPress::backspaceKey) { removeSelected(); return true; }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) { undo(k.getModifiers().isShiftDown()); return true; }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { undo(true); return true; }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'F' || k.getKeyCode() == 'f')) { search.grabKeyboardFocus(); return true; }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'S' || k.getKeyCode() == 's')) { chooseSession(true); return true; }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'O' || k.getKeyCode() == 'o')) { chooseSession(false); return true; }
    return false;
}
void MainComponent::writeDiagnostics(const juce::File& file) {
    auto* object = new juce::DynamicObject(); object->setProperty("product", "AudioChain Windows"); object->setProperty("autoSaveBlocked", restoreFailed); object->setProperty("running", engine.isRunning()); object->setProperty("blocks", static_cast<int>(document.blocks.size())); object->setProperty("wires", static_cast<int>(document.wires.size()));
    object->setProperty("sampleRate", latest.sampleRate); object->setProperty("bufferSize", latest.bufferSize); object->setProperty("audioLoad", latest.audioLoad); object->setProperty("callbacks", static_cast<juce::int64>(latest.callbacks)); object->setProperty("error", latest.error);
    juce::Array<juce::var> controls;
    for (auto* control : {&addButton, &gainButton, &openButton, &saveButton, &undoButton, &redoButton, &deleteButton, &arrangeButton, &startButton, &minusButton, &plusButton}) {
        auto* item = new juce::DynamicObject(); item->setProperty("label", control->getButtonText()); auto bounds = control->getBounds();
        item->setProperty("x", bounds.getX()); item->setProperty("y", bounds.getY()); item->setProperty("width", bounds.getWidth()); item->setProperty("height", bounds.getHeight()); controls.add(juce::var(item));
    }
    object->setProperty("controls", juce::var(controls)); file.replaceWithText(juce::JSON::toString(juce::var(object), true));
}
}
