#include "SessionIO.h"
#include <cmath>
#include <limits>
namespace audiochain {
namespace {
juce::String text(const std::string& s) { return juce::String::fromUTF8(s.data(), static_cast<int>(s.size())); }
juce::var object() { return juce::var(new juce::DynamicObject()); }
bool number(const juce::var& v) { return v.isInt() || v.isInt64() || v.isDouble(); }
bool integer(const juce::var& v) { return v.isInt() || v.isInt64(); }
bool id(const juce::var& value, NodeId& result) {
    if (!integer(value)) return false;auto n=static_cast<juce::int64>(value);
    if (n<=0 || n>std::numeric_limits<NodeId>::max()) return false;result=static_cast<NodeId>(n);return true;
}
}
juce::File defaultSessionFile() { return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("AudioChain").getChildFile("last-windows.audiochain-win.json"); }
juce::Result saveSession(const GraphDocument& doc,const juce::File& file) {
    auto error=doc.validate();if (!error.empty()) return juce::Result::fail(text(error));
    auto root=object();auto* r=root.getDynamicObject();r->setProperty("schema","audiochain-windows-v1");
    r->setProperty("deviceType",text(doc.deviceType));r->setProperty("inputDevice",text(doc.inputDevice));r->setProperty("outputDevice",text(doc.outputDevice));
    r->setProperty("sampleRate",doc.sampleRate);r->setProperty("bufferSize",doc.bufferSize);
    juce::Array<juce::var> blocks,wires;
    for (const auto& b:doc.blocks) {auto v=object();auto* o=v.getDynamicObject();o->setProperty("id",static_cast<juce::int64>(b.id));o->setProperty("kind",b.kind==NodeKind::source?"source":b.kind==NodeKind::output?"output":"plugin");o->setProperty("name",text(b.name));o->setProperty("x",b.x);o->setProperty("y",b.y);o->setProperty("bypass",b.bypass);o->setProperty("generator",b.generator);o->setProperty("pluginXml",text(b.pluginXml));o->setProperty("stateBase64",text(b.stateBase64));blocks.add(v);}
    for (const auto& w:doc.wires) {auto v=object();v.getDynamicObject()->setProperty("from",static_cast<juce::int64>(w.from));v.getDynamicObject()->setProperty("to",static_cast<juce::int64>(w.to));wires.add(v);}
    r->setProperty("blocks",blocks);r->setProperty("wires",wires);
    auto data=juce::JSON::toString(root,true);
    if (data.getNumBytesAsUTF8()>32*1024*1024) return juce::Result::fail(juce::String::fromUTF8("Схема больше 32 MiB."));
    auto directory=file.getParentDirectory().createDirectory();if (directory.failed()) return directory;
    juce::TemporaryFile temporary(file);
    if (!temporary.getFile().replaceWithText(data)) return juce::Result::fail(juce::String::fromUTF8("Не удалось записать временную схему."));
    if (!temporary.overwriteTargetFileWithTemporary()) return juce::Result::fail(juce::String::fromUTF8("Не удалось атомарно заменить схему."));
    return juce::Result::ok();
}
juce::Result loadSession(const juce::File& file,GraphDocument& target) {
    if (!file.existsAsFile() || file.getSize()>32*1024*1024) return juce::Result::fail(juce::String::fromUTF8("Файл схемы отсутствует или больше 32 MiB."));
    juce::var root;auto parsed=juce::JSON::parse(file.loadFileAsString(),root);if (parsed.failed()) return parsed;
    if (!root.isObject() || root["schema"].toString()!="audiochain-windows-v1") return juce::Result::fail(juce::String::fromUTF8("Нужна Windows-схема AudioChain. AU-конфиг macOS требует переназначения плагинов в VST3."));
    for (auto key:{"deviceType","inputDevice","outputDevice"}) if (!root[key].isString() || root[key].toString().length()>4096) return juce::Result::fail(juce::String::fromUTF8("Некорректное аудиоустройство в схеме."));
    if (!number(root["sampleRate"]) || !integer(root["bufferSize"])) return juce::Result::fail(juce::String::fromUTF8("Некорректный формат аудио."));
    auto buffer=static_cast<juce::int64>(root["bufferSize"]);if(buffer<0 || buffer>2048) return juce::Result::fail(juce::String::fromUTF8("Некорректный буфер."));
    GraphDocument doc;doc.deviceType=root["deviceType"].toString().toStdString();doc.inputDevice=root["inputDevice"].toString().toStdString();doc.outputDevice=root["outputDevice"].toString().toStdString();doc.sampleRate=static_cast<double>(root["sampleRate"]);doc.bufferSize=static_cast<int>(buffer);
    auto* blocks=root["blocks"].getArray();auto* wires=root["wires"].getArray();
    if (!blocks || !wires || blocks->size()>4096 || wires->size()>16384) return juce::Result::fail(juce::String::fromUTF8("Некорректный список блоков или проводов."));
    for (const auto& v:*blocks) {
        Block b;if (!v.isObject() || !id(v["id"],b.id) || !v["kind"].isString() || !v["name"].isString() || !number(v["x"]) || !number(v["y"]) || !v["bypass"].isBool() || !v["generator"].isBool() || !v["pluginXml"].isString() || !v["stateBase64"].isString()) return juce::Result::fail(juce::String::fromUTF8("Некорректный блок."));
        const auto kind=v["kind"].toString();if(kind=="source")b.kind=NodeKind::source;else if(kind=="output")b.kind=NodeKind::output;else if(kind=="plugin")b.kind=NodeKind::plugin;else return juce::Result::fail(juce::String::fromUTF8("Неизвестный тип блока."));
        b.name=v["name"].toString().toStdString();b.x=static_cast<float>(static_cast<double>(v["x"]));b.y=static_cast<float>(static_cast<double>(v["y"]));b.bypass=static_cast<bool>(v["bypass"]);b.generator=static_cast<bool>(v["generator"]);b.pluginXml=v["pluginXml"].toString().toStdString();b.stateBase64=v["stateBase64"].toString().toStdString();doc.blocks.push_back(std::move(b));
    }
    for(const auto& v:*wires) {Wire w;if(!v.isObject() || !id(v["from"],w.from) || !id(v["to"],w.to))return juce::Result::fail(juce::String::fromUTF8("Некорректный провод."));doc.wires.push_back(w);}
    auto error=doc.validate();if(!error.empty())return juce::Result::fail(text(error));target=std::move(doc);return juce::Result::ok();
}
}
