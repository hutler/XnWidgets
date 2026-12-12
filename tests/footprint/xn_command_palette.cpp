#include "xn/extensions/command_palette.hpp"

namespace {
const xn::commands::Catalog catalog({{{1, L"Add"}, [] {}}});
volatile auto matches = xn::commands::findCommands(catalog, L"ad").size();
}
