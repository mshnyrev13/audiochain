#include "MainComponent.h"
#include "SessionIO.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>

namespace audiochain {
namespace {
juce::String valueAfter(const juce::StringArray& args,const juce::String& key) {
    const auto index=args.indexOf(key);return index>=0 && index+1<args.size()?args[index+1]:juce::String();
}
juce::var object() {return juce::var(new juce::DynamicObject());}
juce::String sessionTests() {
    const auto directory=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("audiochain-session-test","",false);
    if(directory.createDirectory().failed())return "Cannot create session test directory";
    struct Cleanup {juce::File file;~Cleanup(){file.deleteRecursively();}} cleanup{directory};
    const auto file=directory.getChildFile("roundtrip.json");auto doc=GraphDocument::create();
    doc.inputDevice="Fixture input";doc.outputDevice="Fixture output";doc.bufferSize=1024;
    doc.blocks.push_back({3,NodeKind::plugin,"Gain — тест",500,90,true,false,"builtin:gain",""});
    auto result=saveSession(doc,file);if(result.failed())return result.getErrorMessage();
    auto restored=GraphDocument::create();result=loadSession(file,restored);
    if(result.failed() || restored.blocks.size()!=3 || restored.blocks[2].name!=doc.blocks[2].name || !restored.blocks[2].bypass || restored.inputDevice!=doc.inputDevice || restored.bufferSize!=1024)return "Session round trip mismatch";
    const auto bytes=file.loadFileAsString();auto invalid=doc;invalid.blocks[0].x=-1;
    if(saveSession(invalid,file).wasOk() || file.loadFileAsString()!=bytes)return "Invalid save replaced valid file";
    auto checkBad=[&](const juce::String& json) {file.replaceWithText(json);const auto before=restored.blocks.size();return loadSession(file,restored).failed() && restored.blocks.size()==before && restored.inputDevice==doc.inputDevice;};
    if(!checkBad("{broken"))return "Damaged JSON replaced project";
    if(!checkBad("{\"version\":1,\"blocks\":[]}"))return "macOS AU session silently accepted";
    auto parsed=juce::JSON::parse(bytes);parsed.getDynamicObject()->setProperty("bufferSize",512.5);
    if(!checkBad(juce::JSON::toString(parsed)))return "Fractional buffer accepted";
    parsed=juce::JSON::parse(bytes);parsed["blocks"].getArray()->getReference(0).getDynamicObject()->setProperty("id",-1);
    if(!checkBad(juce::JSON::toString(parsed)))return "Negative ID accepted";
    file.replaceWithText(bytes);restored=GraphDocument::create();
    if(loadSession(file,restored).failed())return "Recovery failed";
    for(const auto& damaged: {juce::String("{broken"),juce::String("{\"version\":1,\"blocks\":[]}")}) {
        file.replaceWithText(damaged);
        {
            MainComponent component(true,file);component.setSize(640,360);
            if(!component.autoSaveBlocked())return "Failed initial restore did not protect original file";
            bool edited=false;
            for(int i=0;i<component.getNumChildComponents();++i)
                if(auto* button=dynamic_cast<juce::TextButton*>(component.getChildComponent(i)))
                    if(button->getButtonText()=="+ Gain") {button->onClick();edited=true;break;}
            if(!edited)return "Cannot exercise edit after failed restore";
        }
        if(file.loadFileAsString()!=damaged)return "Failed initial restore overwrote user bytes on edit/close";
    }
    return {};
}
}
class Application final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override {return "AudioChain";}
    const juce::String getApplicationVersion() override {return "0.1.0";}
    bool moreThanOneInstanceAllowed() override {return true;}
    void initialise(const juce::String&) override {
        const auto args=getCommandLineParameterArray();
        if(args.contains("--version")) {std::cout << "AudioChain Windows 0.1.0-preview.1\n";quit();return;}
        if(args.contains("--scan-vst3")) {
            auto path=valueAfter(args,"--scan-vst3"),output=valueAfter(args,"--scan-output");
            if(path.isEmpty() || output.isEmpty()) {setApplicationReturnValue(2);quit();return;}
            const auto file=juce::File(path);juce::Array<juce::var> descriptions;
            if(file.hasFileExtension("vst3") && file.exists())for(const auto& d:AudioEngine::scanFile(file))descriptions.add(d.createXml()->toString());
            if(!juce::File(output).replaceWithText(juce::JSON::toString(descriptions)) || descriptions.isEmpty())setApplicationReturnValue(1);
            quit();return;
        }
        if(args.contains("--vst3-self-test")) {
            AudioEngine engine;auto error=engine.vst3SelfTest(juce::File(valueAfter(args,"--vst3-self-test")));
            auto report=object();report.getDynamicObject()->setProperty("success",error.isEmpty());report.getDynamicObject()->setProperty("error",error);report.getDynamicObject()->setProperty("hardwareOpened",false);report.getDynamicObject()->setProperty("format","VST3 fixture binary, not a vendor plugin");
            auto output=valueAfter(args,"--report-output");if(output.isEmpty() || !juce::File(output).replaceWithText(juce::JSON::toString(report)))error="Cannot save VST3 test report";
            setApplicationReturnValue(error.isEmpty()?0:1);quit();return;
        }
        if(args.contains("--self-test")) {
            AudioEngine engine;auto error=engine.offlineSelfTest();if(error.isEmpty())error=sessionTests();
            auto report=object();auto* r=report.getDynamicObject();r->setProperty("success",error.isEmpty());r->setProperty("version",getApplicationVersion());r->setProperty("platform",juce::SystemStats::getOperatingSystemName());r->setProperty("error",error);r->setProperty("hardwareOpened",false);
            const auto output=valueAfter(args,"--report-output");if(output.isNotEmpty() && !juce::File(output).replaceWithText(juce::JSON::toString(report)))error="Cannot save self-test report";
            std::cout << (error.isEmpty()?"PASS: offline graph audio and session persistence\n":("FAIL: "+error+"\n").toStdString());
            setApplicationReturnValue(error.isEmpty()?0:1);quit();return;
        }
        if(args.contains("--device-report")) {
            juce::AudioDeviceManager manager;juce::Array<juce::var> types;
            for(auto* type:manager.getAvailableDeviceTypes()) {type->scanForDevices();auto item=object();item.getDynamicObject()->setProperty("type",type->getTypeName());juce::Array<juce::var> inputs,outputs;for(auto n:type->getDeviceNames(true))inputs.add(n);for(auto n:type->getDeviceNames(false))outputs.add(n);item.getDynamicObject()->setProperty("inputs",inputs);item.getDynamicObject()->setProperty("outputs",outputs);types.add(item);}
            auto report=object();report.getDynamicObject()->setProperty("platform",juce::SystemStats::getOperatingSystemName());report.getDynamicObject()->setProperty("version",getApplicationVersion());report.getDynamicObject()->setProperty("deviceTypes",types);report.getDynamicObject()->setProperty("devicesOpened",false);
            auto output=valueAfter(args,"--report-output");if(output.isEmpty() || !juce::File(output).replaceWithText(juce::JSON::toString(report)))setApplicationReturnValue(1);quit();return;
        }
        smoke=args.contains("--ui-smoke");window=std::make_unique<Window>(smoke);
        if(smoke) {
            const auto output=valueAfter(args,"--report-output");
            juce::Timer::callAfterDelay(500,[this,output] {
                auto* content=window->getContentComponent();content->setSize(640,360);
                bool layoutOkay=true;
                const auto layoutFile=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("audiochain-layout",".json",false);
                static_cast<MainComponent*>(content)->writeDiagnostics(layoutFile);
                const auto layout=juce::JSON::parse(layoutFile.loadFileAsString());layoutFile.deleteFile();
                std::vector<juce::Rectangle<int>> rectangles;
                if(const auto* controls=layout["controls"].getArray())for(const auto& item:*controls) {
                    juce::Rectangle<int> r(static_cast<int>(item["x"]),static_cast<int>(item["y"]),static_cast<int>(item["width"]),static_cast<int>(item["height"]));
                    layoutOkay=layoutOkay && content->getLocalBounds().contains(r);
                    for(const auto& old:rectangles)layoutOkay=layoutOkay && !old.intersects(r);
                    rectangles.push_back(r);
                } else layoutOkay=false;
                auto image=content->createComponentSnapshot(content->getLocalBounds());
                auto report=object();report.getDynamicObject()->setProperty("success",image.isValid() && content->getWidth()>=640 && layoutOkay);report.getDynamicObject()->setProperty("width",content->getWidth());report.getDynamicObject()->setProperty("height",content->getHeight());report.getDynamicObject()->setProperty("audioStarted",false);report.getDynamicObject()->setProperty("layout",layout);
                bool okay=image.isValid() && layoutOkay;
                if(output.isNotEmpty()) {auto file=juce::File(output);okay=file.replaceWithText(juce::JSON::toString(report)) && okay;juce::MemoryOutputStream png;okay=juce::PNGImageFormat().writeImageToStream(image,png) && okay;okay=file.withFileExtension("png").replaceWithData(png.getData(),png.getDataSize()) && okay;}
                setApplicationReturnValue(okay?0:1);quit();
            });
        }
    }
    void shutdown() override {window.reset();}
    void systemRequestedQuit() override {quit();}
    void anotherInstanceStarted(const juce::String&) override {}
private:
    class Window final : public juce::DocumentWindow {
    public:
        explicit Window(bool smoke) : DocumentWindow(juce::String::fromUTF8("AudioChain · Windows Preview"),juce::Colour(0xff171b1f),DocumentWindow::allButtons) {
            setUsingNativeTitleBar(true);setResizable(true,true);setResizeLimits(640,360,6000,4000);
            setContentOwned(new MainComponent(!smoke),true);centreWithSize(900,510);setVisible(true);
        }
        void closeButtonPressed() override {juce::JUCEApplication::getInstance()->systemRequestedQuit();}
    };
    bool smoke=false;
    std::unique_ptr<Window> window;
};
}
START_JUCE_APPLICATION(audiochain::Application)
