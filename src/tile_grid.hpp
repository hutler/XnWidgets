#pragma once
#include "xn/ui.hpp"
#include <unordered_map>

namespace xn::ui::detail {
struct TileRect { int x,y,w,h; };
struct TilePainter {
    std::function<void(TileRect,Color)> fill;
    std::function<void(TileRect,const std::wstring&,Color)> text;
    std::function<void(TileRect,const IconRaster&,Color)> image;
};
enum class TileKey { left,right,up,down,home,end,pageUp,pageDown,enter };

// One per mounted control. Geometry is shared by drawing, hit testing and keyboard navigation.
class TileGrid final : public TileView {
public:
    bool setItems(TileItems items) override;
    Id selectedId() const override { return selected_; }
    bool select(Id id) override;
    void setTileWidth(int logicalPixels) override;
    void refresh() override { if (invalidate) invalidate(); }
    void resize(int width,int height,double scale);
    Id hit(int x,int y) const;
    void click(int x,int y,bool twice);
    void key(TileKey key);
    void scroll(double rows);
    void paint(const TilePainter& painter,const Palette& palette,bool focused,double density=1) const;
    std::function<void()> invalidate,changed,activated;
private:
    TileItems model_;
    std::unordered_map<Id,int> index_;
    Id selected_=0;
    int logicalWidth_=128,width_=0,height_=0,columns_=1,firstRow_=0;
    int gap_=6,cardWidth_=128,cardHeight_=120,rowStep_=126,page_=1;
    double scale_=1,wheelRemainder_=0;
    int px(int logical) const;
    int maxFirst() const;
    bool selectionInView() const;
    void reveal();
    void userSelect(Id id,bool ensureVisible);
};
}
