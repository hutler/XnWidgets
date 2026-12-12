#pragma once

// The two factory translation units also build in the headless model target.
// Each native entry point pulls in only its own adapter from the static archive.
namespace xn::ui::detail {
#ifndef XN_HEADLESS_CONTROLS
void enableCollections();
void enableTiles();
#else
inline void enableCollections() {}
inline void enableTiles() {}
#endif
}
