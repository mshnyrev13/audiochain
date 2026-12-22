#include "GraphDocument.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <unordered_map>
#include <unordered_set>

namespace audiochain {
namespace {
struct Index {
    std::unordered_map<NodeId, std::size_t> positions;
    std::vector<std::vector<std::size_t>> incoming, outgoing;
    std::vector<std::size_t> order;
};
std::string indexGraph(const GraphDocument& doc, Index& index) {
    if (doc.blocks.size() < 2 || doc.blocks.size() > 4096 || doc.wires.size() > 16384)
        return "Схема должна содержать 2–4096 блоков и не более 16384 проводов.";
    if (!std::isfinite(doc.sampleRate) || doc.sampleRate < 8000 || doc.sampleRate > 384000)
        return "Некорректная частота дискретизации.";
    if (doc.bufferSize != 128 && doc.bufferSize != 256 && doc.bufferSize != 512 && doc.bufferSize != 1024 && doc.bufferSize != 2048)
        return "Выберите буфер 128, 256, 512, 1024 или 2048.";
    index.incoming.resize(doc.blocks.size()); index.outgoing.resize(doc.blocks.size());
    int sources = 0, outputs = 0;
    for (std::size_t i = 0; i < doc.blocks.size(); ++i) {
        const auto& b = doc.blocks[i];
        if (b.id == 0 || !index.positions.emplace(b.id, i).second) return "Идентификаторы блоков должны быть уникальны и больше нуля.";
        if (!std::isfinite(b.x) || !std::isfinite(b.y) || b.x < 0 || b.y < 0 || b.x > 1000000 || b.y > 1000000)
            return "Некорректные координаты блока.";
        if (b.name.size() > 1024 || b.pluginXml.size() > 1024 * 1024 || b.stateBase64.size() > 24 * 1024 * 1024)
            return "Данные блока превышают допустимый размер.";
        switch (b.kind) {
            case NodeKind::source: ++sources; if (b.generator) return "Источник не является плагином-генератором."; break;
            case NodeKind::output: ++outputs; if (b.generator) return "Выход не является генератором."; break;
            case NodeKind::plugin: if (b.pluginXml.empty()) return "Для плагина не выбрано описание VST3."; break;
            default: return "Неизвестный тип блока.";
        }
    }
    if (sources != 1 || outputs != 1) return "Нужны ровно один источник и один выход.";
    std::unordered_set<std::uint64_t> pairs;
    for (const auto& w : doc.wires) {
        auto from = index.positions.find(w.from), to = index.positions.find(w.to);
        if (from == index.positions.end() || to == index.positions.end() || w.from == w.to)
            return "Провод ссылается на отсутствующий блок или замкнут на себя.";
        if (doc.blocks[from->second].kind == NodeKind::output || doc.blocks[to->second].kind == NodeKind::source || doc.blocks[to->second].generator)
            return "Такое направление соединения не поддерживается.";
        if (!pairs.insert((std::uint64_t(w.from) << 32) | w.to).second) return "Такой провод уже существует.";
        index.incoming[to->second].push_back(from->second); index.outgoing[from->second].push_back(to->second);
    }
    std::vector<std::size_t> degrees;
    std::priority_queue<std::size_t, std::vector<std::size_t>, std::greater<std::size_t>> ready;
    for (std::size_t i = 0; i < doc.blocks.size(); ++i) {
        degrees.push_back(index.incoming[i].size());
        if (degrees.back() == 0) ready.push(i);
    }
    while (!ready.empty()) {
        auto current = ready.top(); ready.pop(); index.order.push_back(current);
        for (auto next : index.outgoing[current]) if (--degrees[next] == 0) ready.push(next);
    }
    if (index.order.size() != doc.blocks.size()) return "Соединение создаёт цикл. Аудиообратная связь запрещена.";
    return {};
}
std::vector<bool> ancestors(const GraphDocument& doc, const Index& index) {
    auto it = std::find_if(doc.blocks.begin(), doc.blocks.end(), [](const auto& b) { return b.kind == NodeKind::output; });
    std::vector<bool> active(doc.blocks.size(), false);
    std::vector<std::size_t> stack {static_cast<std::size_t>(it - doc.blocks.begin())};
    active[stack.back()] = true;
    while (!stack.empty()) {
        auto current = stack.back(); stack.pop_back();
        for (auto previous : index.incoming[current]) if (!active[previous]) { active[previous] = true; stack.push_back(previous); }
    }
    return active;
}
}
GraphDocument GraphDocument::create() {
    GraphDocument d;
    d.blocks.push_back({1, NodeKind::source, "Источник", 28, 90, false, false, {}, {}});
    d.blocks.push_back({2, NodeKind::output, "Выход", 310, 90, false, false, {}, {}});
    d.wires.push_back({1, 2}); return d;
}
const Block* GraphDocument::find(NodeId id) const {
    auto it = std::find_if(blocks.begin(), blocks.end(), [id](const auto& b) { return b.id == id; });
    return it == blocks.end() ? nullptr : &*it;
}
Block* GraphDocument::find(NodeId id) { return const_cast<Block*>(static_cast<const GraphDocument*>(this)->find(id)); }
NodeId GraphDocument::nextId() const {
    NodeId result = 0; for (const auto& b : blocks) result = std::max(result, b.id);
    return result == std::numeric_limits<NodeId>::max() ? 0 : result + 1;
}
std::string GraphDocument::validate(bool playback) const {
    Index index; auto error = indexGraph(*this, index); if (!error.empty() || !playback) return error;
    auto active = ancestors(*this, index);
    for (std::size_t i = 0; i < blocks.size(); ++i) if (active[i] && blocks[i].kind != NodeKind::source && !blocks[i].generator && index.incoming[i].empty())
        return "Нет сигнала у «" + blocks[i].name + "». Соедините блок с источником или генератором.";
    return {};
}
std::vector<NodeId> GraphDocument::activeOrder() const {
    Index index; if (!indexGraph(*this, index).empty()) return {};
    const auto active = ancestors(*this, index); std::vector<NodeId> result;
    for (auto i : index.order) if (active[i]) result.push_back(blocks[i].id); return result;
}
bool GraphDocument::connect(NodeId from, NodeId to, std::string& error) {
    wires.push_back({from, to}); error = validate();
    if (!error.empty()) { wires.pop_back(); return false; } return true;
}
bool GraphDocument::disconnect(NodeId from, NodeId to) {
    auto it = std::find(wires.begin(), wires.end(), Wire{from, to});
    if (it == wires.end()) return false; wires.erase(it); return true;
}
bool GraphDocument::remove(NodeId id) {
    auto b = find(id); if (!b || b->kind != NodeKind::plugin) return false;
    blocks.erase(std::remove_if(blocks.begin(), blocks.end(), [id](const auto& b) { return b.id == id; }), blocks.end());
    wires.erase(std::remove_if(wires.begin(), wires.end(), [id](const auto& w) { return w.from == id || w.to == id; }), wires.end()); return true;
}
}
