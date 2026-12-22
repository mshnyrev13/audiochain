#include "GraphDocument.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace audiochain;
static void check(bool valid, const char* message) { if (!valid) throw std::runtime_error(message); }
static Block gain(NodeId id) { return {id, NodeKind::plugin, "Gain", float(id * 200), 90, false, false, "builtin:gain", {}}; }
int main() {
    try {
        auto d = GraphDocument::create(); check(d.validate(true).empty(), "Initial route invalid");
        check(d.activeOrder() == std::vector<NodeId>({1,2}), "Initial order");
        d.blocks.push_back(gain(3)); check(d.activeOrder() == std::vector<NodeId>({1,2}), "Detached plugin became active");
        std::string error; check(!d.connect(1,2,error) && d.wires.size()==1, "Duplicate cable transaction");
        check(!d.connect(2,1,error) && d.wires.size()==1, "Backwards cable transaction");
        d.disconnect(1,2); check(!d.validate(true).empty(), "Disconnected output accepted");
        check(d.connect(1,3,error) && d.connect(3,2,error), "Serial route failed");
        check(d.activeOrder() == std::vector<NodeId>({1,3,2}), "Serial topology order");
        d.blocks.push_back(gain(4)); check(d.connect(1,4,error) && d.connect(4,2,error), "Parallel branch failed");
        check(d.activeOrder() == std::vector<NodeId>({1,3,4,2}), "Parallel stable topology");
        auto wires = d.wires.size(); check(d.connect(3,4,error), "Cross branch connection");
        check(!d.connect(4,3,error) && d.wires.size()==wires+1, "Cycle accepted or valid cables lost");
        check(!d.remove(1) && !d.remove(2), "I/O deletion accepted");
        check(d.remove(3) && d.find(3)==nullptr && d.validate().empty(), "Plugin removal lost graph consistency");
        d.blocks.push_back(gain(5)); d.blocks.back().generator=true;
        check(!d.connect(1,5,error), "Generator audio input accepted"); check(d.connect(5,2,error), "Generator output failed");
        auto invalid=d; invalid.blocks[0].x=std::numeric_limits<float>::quiet_NaN(); check(!invalid.validate().empty(), "NaN position accepted");
        invalid=d;invalid.blocks.push_back(invalid.blocks[0]); check(!invalid.validate().empty(), "Duplicate IDs accepted");
        invalid=d;invalid.wires.push_back({999,2});check(!invalid.validate().empty(),"Missing cable endpoint accepted");
        invalid=d;invalid.bufferSize=17;check(!invalid.validate().empty(),"Unsupported buffer accepted");
        invalid=d;invalid.blocks.back().id=std::numeric_limits<NodeId>::max();check(invalid.nextId()==0,"ID overflow not detected");
        auto large=GraphDocument::create();large.wires.clear();NodeId previous=1;
        for (NodeId id=3;id<1003;++id) {large.blocks.push_back(gain(id));large.wires.push_back({previous,id});previous=id;}
        large.wires.push_back({previous,2});check(large.validate(true).empty() && large.activeOrder().size()==1002,"Long chain lost nodes");
        std::cout << "PASS: stable serial/parallel DAG, detached nodes, transactional cables, cycles, generators, deletion, invalid data, 1002-node chain\n";return 0;
    } catch (const std::exception& e) {std::cerr << "FAIL: " << e.what() << '\n';return 1;}
}
