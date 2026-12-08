#pragma once
#include "xn/ui.hpp"
#include <unordered_map>
#include <unordered_set>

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
    explicit TileGrid(std::shared_ptr<const TileOptions> options = {}) : options_(std::move(options)) {}
    bool setItems(TileItems items) override;
    Id selectedId() const override { return selected_; }
    std::vector<Id> selectedIds() const override;
    Id anchorId() const override { return anchor_; }
    bool select(Id id) override;
    bool beginRename(Id id,const std::wstring& initial,TileRename handlers) override;
    Id editingId() const { return editId_; }
    void submitRename(const std::wstring& value);
    void cancelRename();
    std::function<bool(TileRect,const std::wstring&)> openEditor;
    std::function<void(TileRect)> positionEditor;
    std::function<void()> closeEditor;
    void setTileWidth(int logicalPixels) override;
    void refresh() override { if (invalidate) invalidate(); }
    void resize(int width,int height,double scale);
    Id hit(int x,int y) const;
    void press(TilePointer point,bool toggle=false,bool range=false,bool twice=false);
    void move(TilePointer point);
    void release(TilePointer point);
    void cancel();
    void context(TilePointer point);
    bool keyboardContext(const std::function<MenuPoint(int,int)>& toScreen);
    bool tracking() const { return pressed_!=0 || marquee_.has_value(); }
    bool acceptsDrag() const { return options_ && options_->onDrag; }
    void key(TileKey key,bool range=false);
    void scroll(double rows);
    void paint(const TilePainter& painter,const Palette& palette,bool focused,double density=1) const;
    std::function<void()> invalidate,changed,activated;
private:
    enum class BoxMode { replace, add, toggle };
    struct Marquee {
        BoxMode mode;
        int startRow;
        bool active=false;
    };
    struct BoxBounds {
        int left,right;
        long long top,bottom; // Inclusive content pixels, independent of scrolling.
    };
    std::optional<Marquee> marquee_;
    Id editId_=0;
    TileRename rename_;
    bool submitting_=false, cancelPending_=false;
    TileRect editorBounds_{};
    TileItems model_;
    std::unordered_map<Id,int> index_;
    std::shared_ptr<const TileOptions> options_;
    std::unordered_set<Id> selection_;
    Id selected_=0, anchor_=0, pressed_=0, hoverTarget_=0;
    bool collapseOnRelease_=false;
    TilePointer origin_, last_;
    std::vector<Id> dragged_;
    int logicalWidth_=128,width_=0,height_=0,columns_=1,firstRow_=0;
    int gap_=6,cardWidth_=128,cardHeight_=120,rowStep_=126,page_=1;
    double scale_=1,wheelRemainder_=0;
    int px(int logical) const;
    int maxFirst() const;
    bool selectionInView() const;
    void reveal(Id id);
    void reveal() { reveal(selected_); }
    TileRect nameRect(int x,int y) const;
    TileRect visibleNameRect(Id id) const;
    void updateEditor();
    void finishRename(bool cancelled);
    void userSelect(Id id,bool toggle,bool range,bool ensureVisible);
    bool pastThreshold(TilePointer point) const;
    BoxBounds boxBounds(TilePointer point) const;
    bool intersectsBox(const BoxBounds& box,size_t index) const;
    void finishBox(TilePointer point);
};
}
