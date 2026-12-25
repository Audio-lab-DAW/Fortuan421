// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone.
// The level at each device of one track (Ilja, 25 Dec 2026): {"cmd":"levels","n":"<node>"|"@master"|""} says whose devices are
// in sight; "" = none. Only that chain is measured (ChainSlot::level, core/graph.h), and it comes in the meter frames beside the devices'
// display reports: "dl":{"<fx id>":[peak of what comes out, energy in, energy out]}, the energies over about a second. "inst" is what
// goes into the first of them, the instrument. A reload keeps the
// asking by the track's id. An export never measures. Check: tools/native-lab/nb_device_gain_check.py.
static void lvCarry() {   // also after a swap (parts/scene.inc)
    BusGraph* g = E.graph; if (!g) return;
    for (auto& nd : g->nodes) if (nd.chain) nd.chain->levels.store(!E.dlNode.empty() && nd.id == E.dlNode, std::memory_order_relaxed);
    if (g->masterChain) g->masterChain->levels.store(E.dlNode == "@master", std::memory_order_relaxed);
}
static std::string lvCmd(const Msg& m) {
    E.dlNode = m.str("n"); lvCarry();
    return "\"ok\":" + std::string(tf(E.dlNode.empty() || E.dlNode == "@master" || (E.graph && E.graph->find(E.dlNode) >= 0)));
}
