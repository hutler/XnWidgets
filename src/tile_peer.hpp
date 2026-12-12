#pragma once
#include "xn/ui.hpp"
#include <atomic>

namespace xn::ui::detail {
struct TileRect { int x,y,w,h; };
struct TilePainter {
    std::function<void(TileRect,Color)> fill;
    std::function<void(TileRect,const std::wstring&,Color)> text;
    std::function<void(TileRect,const IconRaster&,Color)> image;
};
enum class TileKey { left,right,up,down,home,end,pageUp,pageDown,enter };

// Native hosts forward input without referencing the implementation in tile_grid.cpp.
class TilePeer : public TileView {
public:
    virtual void submitRename(const std::wstring& value)=0;
    virtual void cancelRename()=0;
    virtual void resize(int width,int height,double scale)=0;
    virtual Id hit(int x,int y) const=0;
    virtual void press(TilePointer point,bool toggle,bool range,bool twice)=0;
    virtual void move(TilePointer point)=0;
    virtual void release(TilePointer point)=0;
    virtual void cancel()=0;
    virtual void context(TilePointer point)=0;
    virtual bool keyboardContext(const std::function<MenuPoint(int,int)>& toScreen)=0;
    virtual bool tracking() const=0;
    virtual void key(TileKey key,bool range=false)=0;
    virtual void scroll(double rows)=0;
    virtual void paint(const TilePainter&,const Palette&,bool focused,double density=1) const=0;
    std::function<bool(TileRect,const std::wstring&)> openEditor;
    std::function<void(TileRect)> positionEditor;
    std::function<void()> closeEditor;
    std::function<void()> invalidate,changed,activated;
};

// Only tileView() publishes this factory. The hosts never name TileGrid, so
// static linkers can leave the entire tile model in the archive. Form
// descriptions can be built on different threads, independently of mounting.
using TileFactory = std::shared_ptr<TilePeer> (*)(const Widget&);
std::shared_ptr<TilePeer> mountTiles(const Widget&);
inline std::atomic<TileFactory> tileFactory{nullptr};
}
