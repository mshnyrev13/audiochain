#pragma once
#include "AudioEngine.h"
#include "SessionIO.h"
#include <optional>
#include <vector>

namespace audiochain {
class MainComponent final : public juce::Component, private juce::Timer {
public:
    explicit MainComponent(bool restoreLast = true, juce::File sessionFileOverride = {});
    ~MainComponent() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    void writeDiagnostics(const juce::File&);
    bool autoSaveBlocked() const { return restoreFailed; }
private:
    class Canvas;
    class EditorWindow;
    std::unique_ptr<Canvas> canvas;
    juce::Viewport viewport;
    AudioEngine engine;
    GraphDocument document = GraphDocument::create();
    std::vector<GraphDocument> past, future;
    std::vector<std::unique_ptr<EditorWindow>> editors;
    std::optional<NodeId> selected, pendingPort;
    std::optional<Wire> selectedWire;
    juce::TextButton addButton {"+ VST3"}, gainButton {"+ Gain"}, openButton {juce::String::fromUTF8("Открыть")}, saveButton {juce::String::fromUTF8("Сохранить")};
    juce::TextButton undoButton {juce::String::fromUTF8("↶")}, redoButton {juce::String::fromUTF8("↷")}, deleteButton {juce::String::fromUTF8("Удалить")}, arrangeButton {juce::String::fromUTF8("Выровнять")};
    juce::TextButton startButton {juce::String::fromUTF8("Старт")}, minusButton {juce::String::fromUTF8("−")}, plusButton {"+"};
    juce::Label zoomLabel, statusLabel;
    juce::TextEditor search;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ChildProcess scanner;
    juce::File scanOutput;
    juce::uint32 scanStarted = 0;
    bool scanning = false;
    bool persistent = true;
    juce::File sessionFile;
    bool restoreFailed = false;
    bool editorsPrepared = false;
    juce::Component::SafePointer<juce::DialogWindow> settingsDialog;
    float zoom = 1.0f;
    EngineMetrics latest;
    juce::String status {juce::String::fromUTF8("Выберите источник и выход двойным кликом по блокам.")};
    void timerCallback() override;
    void remember();
    void refresh();
    void setZoom(float);
    void changed();
    void undo(bool redo);
    void removeSelected();
    void addGain();
    void choosePlugin();
    void completeScan();
    void addDescription(const juce::PluginDescription&);
    void chooseSession(bool save);
    void startStop();
    void closeEditors();
    void openBlock(NodeId);
    void settings(NodeId);
    void arrange();
    void centreSearch();
    void persist();
    bool editingAllowed() const { return !engine.isRunning() && !scanning; }
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
}
