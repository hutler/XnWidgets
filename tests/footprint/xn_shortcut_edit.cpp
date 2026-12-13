#include "xn/extensions/shortcut_edit.hpp"

namespace {
xn::ShortcutEdit edit(xn::commands::Catalog({{{1,L"Run",{L'R'}},[]{}}}));
auto caption=edit.caption(1);
}
