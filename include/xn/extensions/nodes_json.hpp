#pragma once

#include "xn/extensions/nodes.hpp"
#include <iosfwd>

namespace xn::nodes {
// Optional xn_nodes_json target. The stream and its storage belong to the caller.
bool writeJson(std::ostream& out, const Graph& graph);
bool readJson(std::istream& in, Graph& graph);
}
