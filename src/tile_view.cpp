#include "tile_peer.hpp"
#include "native_controls.hpp"

namespace xn::ui {
Widget tileView(Id id, TileItems items, int tileWidth) {
    return tileView(id,std::move(items),tileWidth,{});
}
Widget tileView(Id id, TileItems items, int tileWidth, TileOptions options) {
    Widget result{Type::tiles,id};
    detail::enableTiles();
    detail::tileFactory.store(detail::mountTiles, std::memory_order_relaxed);
    result.tileItems=std::make_shared<const TileItems>(std::move(items));
    result.tileWidth=tileWidth;
    if (options.multiple || options.onDrag || options.onContext || options.onRenameRequest)
        result.tileOptions=std::make_shared<const TileOptions>(std::move(options));
    result.minViewportHeight=240;
    result.grow=true;
    return result;
}
}
