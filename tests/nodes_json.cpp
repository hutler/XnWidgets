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
    if (file.str().find("\"version\": 1") == std::string::npos) return 1;

    graph.registerType({L"Group", {}, true});
    const auto owner = graph.add(L"Group",{0,0});
    auto& child = *graph.subgraph(owner);
    const auto inner = child.add(L"Group",{2,3});
    auto& leaf = *child.subgraph(inner);
    leaf.registerType({L"Leaf",{}}); // Locally registered type.
    const auto member = leaf.add(L"Leaf", {11,12}, L"Nested");
    const auto group = leaf.comment(L"Contents", {member});
    std::stringstream nested;
    if (!writeJson(nested,graph) || !readJson(nested,restored)) return 1;
    const auto* outer = restored.subgraph(owner);
    const auto* deep = outer ? outer->subgraph(inner) : nullptr;
    if (!deep || deep->nodes().at(member).position.y != 12 || !deep->comments().at(group).nodes.count(member) ||
        restored.types().count(L"Leaf") || !restored.types().at(L"Group").ownsSubgraph) return 1;
    std::ostringstream roundtrip;
    if (!writeJson(roundtrip,restored) || roundtrip.str() != nested.str()) return 1;
    // Break only the innermost node. The open document must survive the failed load.
    auto invalid = nested.str();
    const std::string type = "\"type\": \"Leaf\"";
    invalid.replace(invalid.find(type),type.size(), "\"type\": \"Unknown\"");
    std::istringstream malformed(invalid);
    if (readJson(malformed,restored)) return 1;
    std::ostringstream unchanged;
    if (!writeJson(unchanged,restored) || unchanged.str() != nested.str()) return 1;
}
