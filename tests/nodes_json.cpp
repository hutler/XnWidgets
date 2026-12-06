#include "xn/extensions/nodes_json.hpp"
#include <sstream>

int main() {
    using namespace xn::nodes;
    Graph graph;
    graph.registerType({L"\u0422\u0438\u043f",{{1,L"in",L"N",true},{2,L"out",L"N",false}}});
    const auto a = graph.add(L"\u0422\u0438\u043f",{2,3},L"line\n\"A\""), b = graph.add(L"\u0422\u0438\u043f",{5,6});
    const auto l = graph.connect({a,2},{b,1});
    graph.insertBend(l,0,{12.25,-8});
    graph.comment(L"\U0001F4A1",{a,b});
    std::stringstream file;
    if (!writeJson(file,graph)) return 1;
    Graph restored;
    if (!readJson(file,restored) || restored.links().at(l).bends[0].x != 12.25 ||
        restored.nodes().at(a).title != graph.nodes().at(a).title) return 1;
    std::ostringstream copy;
    if (!writeJson(copy,restored) || file.str() != copy.str()) return 1;
    std::istringstream bad("{\"version\":1,\"nodes\":[]}");
    if (readJson(bad,restored) || restored.nodes().size() != 2) return 1;
}
