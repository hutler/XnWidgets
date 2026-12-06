#define _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING
#include "xn/extensions/nodes_json.hpp"
#include <nlohmann/json.hpp>
#include <climits>
#include <codecvt>
#include <locale>

namespace xn::nodes {
namespace {
using Json = nlohmann::json;
#if WCHAR_MAX <= 0xffff
using Encoding = std::codecvt_utf8_utf16<wchar_t>;
#else
using Encoding = std::codecvt_utf8<wchar_t>;
#endif
std::string utf8(const std::wstring& s) { return std::wstring_convert<Encoding>().to_bytes(s); }
std::wstring wide(const Json& s) { return std::wstring_convert<Encoding>().from_bytes(s.get<std::string>()); }
int integer(const Json& value) {
    if (!value.is_number_integer() || value < 1 || value >= INT_MAX) throw std::invalid_argument("invalid graph ID");
    return value.get<int>();
}
const Json& array(const Json& value) {
    if (!value.is_array()) throw std::invalid_argument("expected an array");
    return value;
}
Point point(const Json& value) {
    if (array(value).size() != 2) throw std::invalid_argument("invalid point");
    return {value.at(0).get<double>(), value.at(1).get<double>()};
}
Port port(const Json& value) {
    if (array(value).size() != 2) throw std::invalid_argument("invalid port");
    return {integer(value.at(0)), integer(value.at(1))};
}
}

bool writeJson(std::ostream& out, const Graph& graph) {
    try {
        Json document{{"version",1}, {"types",Json::array()}, {"nodes",Json::array()},
                      {"links",Json::array()}, {"comments",Json::array()}};
        for (const auto& [name,type] : graph.types()) {
            Json sockets = Json::array();
            for (const auto& s : type.sockets)
                sockets.push_back({{"id",s.id},{"name",utf8(s.title)},{"type",utf8(s.type)},{"input",s.input}});
            document["types"].push_back({{"name",utf8(name)},{"sockets",std::move(sockets)}});
        }
        for (const auto& [id,n] : graph.nodes())
            document["nodes"].push_back({{"id",id},{"type",utf8(n.type)},{"name",utf8(n.title)},{"at",{n.position.x,n.position.y}}});
        for (const auto& [id,l] : graph.links()) {
            Json bends = Json::array();
            for (Point p : l.bends) bends.push_back({p.x,p.y});
            document["links"].push_back({{"id",id},{"from",{l.from.node,l.from.socket}},{"to",{l.to.node,l.to.socket}},{"bends",std::move(bends)}});
        }
        for (const auto& [id,c] : graph.comments())
            document["comments"].push_back({{"id",id},{"text",utf8(c.text)},{"nodes",c.nodes}});
        return bool(out << document.dump(2));
    } catch (const std::exception&) { return false; }
}

bool readJson(std::istream& in, Graph& graph) {
    try {
        const auto document = Json::parse(in);
        if (document.at("version") != 1) return false;
        GraphData data;
        for (const auto& t : array(document.at("types"))) {
            NodeType type{wide(t.at("name")),{}};
            for (const auto& s : array(t.at("sockets")))
                type.sockets.push_back({integer(s.at("id")),wide(s.at("name")),wide(s.at("type")),s.at("input").get<bool>()});
            data.types.push_back(std::move(type));
        }
        for (const auto& n : array(document.at("nodes")))
            data.content.nodes.push_back({integer(n.at("id")),wide(n.at("type")),wide(n.at("name")),point(n.at("at"))});
        for (const auto& l : array(document.at("links"))) {
            Link link{integer(l.at("id")),port(l.at("from")),port(l.at("to")),{}};
            for (const auto& p : array(l.at("bends"))) link.bends.push_back(point(p));
            data.content.links.push_back(std::move(link));
        }
        for (const auto& c : array(document.at("comments"))) {
            Comment group{integer(c.at("id")), wide(c.at("text")),{}};
            for (const auto& id : array(c.at("nodes"))) group.nodes.insert(integer(id));
            data.content.comments.push_back(std::move(group));
        }
        return graph.restore(data);
    } catch (const std::exception&) { return false; }
}
} // namespace xn::nodes
