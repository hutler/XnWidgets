#include "xn/extensions/thumbnails.hpp"
#include "tile_grid.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace xn;
using namespace xn::thumbnails;
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
std::shared_ptr<ui::Icon> image(int size) {
    auto icon = std::make_shared<ui::Icon>();
    icon->width = icon->height = size;
    icon->pixels.resize(size_t(size)*size,0xff557788);
    return icon;
}
Request next(Cache& cache) {
    auto r = cache.take();
    require(r.has_value(),"expected a thumbnail request");
    return std::move(*r);
}

void lifetime() {
    Key a{11,1,16}, b{22,2,16};
    Cache cache(4096,2);
    require(!cache.lookup({0,1,16}) && !cache.lookup({1,1,0}) && !cache.take(),"invalid keys");
    for (int i=0;i<100;++i) require(!cache.lookup(a),"placeholder");
    cache.lookup(b);
    cache.lookup(a);
    auto first = next(cache);
    require(first.key.id==11 && cache.stats().queued==1,"recently visible first");
    cache.lookup(a);
    auto second = next(cache);
    require(second.key.id==22 && !cache.take() && cache.stats().inFlight==2,"coalesce pending work");
    ++a.version;
    cache.lookup(a);
    auto current = next(cache);
    auto pixels = image(16);
    require(current.complete(pixels) && !first.complete(image(16)) && !current.complete({}),
            "duplicate and old version rejected after fresh result");
    require(second.complete(image(16)) && cache.lookup(a)==pixels,"independent out-of-order results");
    cache.invalidate(a.id);
    cache.lookup(a);
    auto old = next(cache);
    a.pixels=32;
    cache.lookup(a);
    auto resized = next(cache);
    require(!old.complete(pixels) && resized.key.pixels==32,"old scale ignored");
    cache.clear();
    cache.lookup(a);
    auto reopened = next(cache);
    require(!resized.complete(pixels) && reopened.complete(image(32)),"same key from previous folder");
    auto late = [&] {
        Cache temporary(1024);
        temporary.lookup(b);
        return next(temporary);
    }();
    require(!late.complete(pixels),"reply after panel destruction");
}

void limits() {
    Cache cache(512,2);
    auto add = [&](int id) {
        cache.lookup({id,1,8});
        require(next(cache).complete(image(8)),"accept image");
    };
    add(1);
    add(2);
    require(bool(cache.lookup({1,1,8})),"touch first");
    add(3);
    require(cache.stats().bytes==512 && cache.stats().images==2 && cache.lookup({1,1,8}) &&
            !cache.lookup({2,1,8}),"evict least recently used");
    auto multi=image(8);
    multi->variants.push_back(*image(16));
    require(!next(cache).complete(multi) && cache.stats().bytes==512,"variants count towards budget");
    cache.lookup({2,1,8});
    require(!cache.take(),"oversize suppressed on repaint");
    cache.invalidate(2);
    cache.lookup({2,1,8});
    require(!next(cache).complete({}),"loader failure");
    cache.lookup({2,1,8});
    require(!cache.take(),"failed image stays a placeholder");
    for (int id=10;id<100;++id) cache.lookup({id,1,8});
    require(cache.stats().queued==2,"bounded waiting queue");
    auto first = next(cache), second = next(cache);
    cache.lookup({100,1,8});
    require(!cache.take() && cache.stats().inFlight==2,"bounded in-flight queue");
    require(first.complete(image(8)) && next(cache).key.id==100,"resume after completion");
    Cache empty(0);
    require(!empty.lookup({1,1,8}) && !empty.take(),"disabled cache");
}

void scrollCatalog() {
    using namespace ui::detail;
    constexpr size_t budget=16*16*4*12;
    Cache cache(budget,24);
    TileGrid grid;
    grid.resize(430,240,1);
    ui::TileItems items;
    std::vector<ui::Id> visible;
    for (int i=1;i<=10000;++i) items.items.push_back({i,L"Asset",L"Texture"});
    items.thumbnail=[&](ui::Id id,int pixels) {
        visible.push_back(id);
        return cache.lookup({id,1,pixels});
    };
    int painted=0, refreshes=0;
    TilePainter painter{[](auto,auto){},[](auto,const auto&,auto){},
                        [&](auto,const auto&,auto){ ++painted; }};
    grid.invalidate=[&]{ ++refreshes; };
    require(grid.setItems(items) && grid.select(3),"populate and select");
    auto paint=[&] {
        visible.clear();
        grid.paint(painter,ui::lightPalette,false);
    };
    paint();
    auto stale=next(cache);
    require(!painted && visible.size()==6,"six initial placeholders");
    for (int i=0;i<1667;++i) {
        grid.scroll(2);
        paint();
        require(cache.stats().queued<=24 && cache.stats().bytes<=budget,"fast scroll is bounded");
    }
    require(visible.back()==10000 && grid.selectedId()==3,"scrolled through ten thousand, selection intact");
    auto latest=next(cache);
    require(latest.key.id==10000 && latest.complete(image(16)),"bottom outranks old offscreen requests");
    grid.refresh();
    paint();
    require(painted==1 && refreshes>0,"visible reply drawn");
    cache.clear();
    std::reverse(items.items.begin(),items.items.end());
    require(grid.setItems(items) && grid.selectedId()==3,"reverse preserves selection");
    grid.setTileWidth(184);
    grid.resize(430,270,1.25);
    grid.select(3);
    grid.paint(painter,ui::lightPalette,false,2);
    auto scaled=next(cache);
    require(scaled.key.pixels>latest.key.pixels && !stale.complete(image(16)),"density changes requested pixels");
    require(scaled.complete(image(16)) && grid.selectedId()==3,"selection survives completion");
}
}
int main() {
    try { lifetime(); limits(); scrollCatalog(); }
    catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
