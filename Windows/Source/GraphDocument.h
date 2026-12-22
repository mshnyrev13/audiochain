#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace audiochain {
using NodeId = std::uint32_t;
enum class NodeKind { source, plugin, output };
struct Block {
    NodeId id = 0;
    NodeKind kind = NodeKind::plugin;
    std::string name;
    float x = 0, y = 0;
    bool bypass = false;
    bool generator = false;
    std::string pluginXml;
    std::string stateBase64;
};
struct Wire {
    NodeId from = 0, to = 0;
    bool operator==(const Wire& other) const { return from == other.from && to == other.to; }
};
struct GraphDocument {
    std::vector<Block> blocks;
    std::vector<Wire> wires;
    std::string deviceType = "Windows Audio";
    std::string inputDevice, outputDevice;
    double sampleRate = 48000;
    int bufferSize = 512;
    static GraphDocument create();
    const Block* find(NodeId) const;
    Block* find(NodeId);
    NodeId nextId() const;
    std::string validate(bool playback = false) const;
    std::vector<NodeId> activeOrder() const;
    bool connect(NodeId from, NodeId to, std::string& error);
    bool disconnect(NodeId from, NodeId to);
    bool remove(NodeId);
};
}
