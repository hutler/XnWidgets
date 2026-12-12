#include "tile_grid.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace xn::ui {
namespace {
std::shared_ptr<detail::TilePeer> mountTiles(const Widget& w) {
    auto grid=std::make_shared<detail::TileGrid>(w.tileOptions);
    grid->setTileWidth(w.tileWidth);
    if (w.tileItems) grid->setItems(*w.tileItems);
    return grid;
}
}

Widget tileView(Id id, TileItems items, int tileWidth) {
    return tileView(id,std::move(items),tileWidth,{});
}
Widget tileView(Id id, TileItems items, int tileWidth, TileOptions options) {
    Widget result{Type::tiles,id};
    detail::tileFactory.store(mountTiles, std::memory_order_relaxed);
    result.tileItems=std::make_shared<const TileItems>(std::move(items));
    result.tileWidth=tileWidth;
    if (options.multiple || options.onDrag || options.onContext || options.onRenameRequest)
        result.tileOptions=std::make_shared<const TileOptions>(std::move(options));
    result.minViewportHeight=240;
    result.grow=true;
    return result;
}
}

namespace xn::ui::detail {
int TileGrid::px(int n) const { return std::max(1,int(std::lround(n*scale_))); }
int TileGrid::maxFirst() const {
    const auto count=static_cast<int>(model_.items.size());
    const int rows=count ? 1+(count-1)/columns_ : 0;
    return std::max(0,rows-page_);
}
bool TileGrid::selectionInView() const {
    if (!selected_ || !height_) return false;
    const int row=index_.at(selected_)/columns_;
    return row>=firstRow_ && row-firstRow_<page_;
}
void TileGrid::reveal(Id id) {
    if (id) {
        const int row=index_.at(id)/columns_;
        firstRow_=std::clamp(firstRow_,std::max(0,row-page_+1),row);
    }
    firstRow_=std::clamp(firstRow_,0,maxFirst());
}
bool TileGrid::setItems(TileItems items) {
    if (items.items.size()>size_t(std::numeric_limits<int>::max())) return false;
    decltype(index_) next;
    for (size_t i=0;i<items.items.size();++i) {
        const Id id=items.items[i].id;
        if (id<=0 || !next.emplace(id,static_cast<int>(i)).second) return false;
    }
    if (marquee_) cancel();
    const bool visible=selectionInView();
    if (!model_.items.empty()) {
        auto anchor=next.find(model_.items[size_t(firstRow_)*columns_].id);
        if (anchor!=next.end()) firstRow_=anchor->second/columns_;
    }
    model_=std::move(items);
    index_=std::move(next);
    for (auto it=selection_.begin();it!=selection_.end();) {
        if (!index_.count(*it)) it=selection_.erase(it);
        else ++it;
    }
    if (!index_.count(selected_)) selected_=selection_.empty() ? 0 : selectedIds().front();
    if (!index_.count(anchor_)) anchor_=selected_;
    firstRow_=std::clamp(firstRow_,0,maxFirst());
    if (visible) reveal();
    updateEditor();
    if (tracking() && (!index_.count(pressed_) || std::any_of(dragged_.begin(),dragged_.end(),
            [&](Id id){ return !index_.count(id); }))) cancel();
    refresh();
    return true;
}
std::vector<Id> TileGrid::selectedIds() const {
    std::vector<Id> ids(selection_.begin(),selection_.end());
    std::sort(ids.begin(),ids.end(),[&](Id a,Id b){return index_.at(a)<index_.at(b);});
    return ids;
}
bool TileGrid::select(Id id) {
    if (id && !index_.count(id)) return false;
    selection_.clear();
    if (id) selection_.insert(id);
    selected_=anchor_=id;
    cancel();
    reveal();
    refresh();
    return true;
}
TileRect TileGrid::nameRect(int x,int y) const {
    const int inset=px(6),line=px(18);
    return {x+inset,y+cardHeight_-2*line-inset,cardWidth_-2*inset,line};
}
TileRect TileGrid::visibleNameRect(Id id) const {
    const auto index=index_.at(id);
    const int x=gap_+(index%columns_)*(cardWidth_+gap_);
    const int y=gap_+(index/columns_-firstRow_)*rowStep_;
    auto rect=nameRect(x,y);
    rect.h=std::min(rect.h,height_-rect.y);
    return rect;
}
bool TileGrid::beginRename(Id id,const std::wstring& initial,TileRename handlers) {
    if (editId_ || !openEditor || !handlers.commit || !index_.count(id) ||
        initial.find_first_of(L"\r\n")!=std::wstring::npos || initial.find(L'\0')!=std::wstring::npos) return false;
    cancel();
    reveal(id);
    editId_=id;
    rename_=std::move(handlers);
    editorBounds_=visibleNameRect(id);
    if (editorBounds_.w<=0 || editorBounds_.h<=0 || !openEditor(editorBounds_,initial)) {
        rename_={};
        editId_=0;
        refresh();
        return false;
    }
    refresh();
    return true;
}
void TileGrid::updateEditor() {
    if (!editId_) return;
    if (!index_.count(editId_)) { cancelRename(); return; }
    reveal(editId_);
    auto rect=visibleNameRect(editId_);
    if (rect.w<=0 || rect.h<=0) { cancelRename(); return; }
    if (rect.x==editorBounds_.x && rect.y==editorBounds_.y &&
        rect.w==editorBounds_.w && rect.h==editorBounds_.h) return;
    editorBounds_=rect;
    if (positionEditor) positionEditor(rect);
}
void TileGrid::submitRename(const std::wstring& value) {
    if (!editId_ || submitting_) return;
    submitting_=true;
    const bool accepted=rename_.commit(editId_,value);
    submitting_=false;
    if (accepted || cancelPending_) finishRename(!accepted);
}
void TileGrid::cancelRename() {
    if (!editId_) return;
    if (submitting_) { cancelPending_=true; return; }
    finishRename(true);
}
void TileGrid::finishRename(bool cancelled) {
    const auto id=editId_;
    auto handlers=std::move(rename_);
    editId_=0;
    cancelPending_=false;
    if (closeEditor) closeEditor();
    refresh();
    if (cancelled && handlers.cancel) handlers.cancel(id);
}
void TileGrid::setTileWidth(int value) {
    if (marquee_) cancel();
    logicalWidth_=std::clamp(value,64,320);
    resize(width_,height_,scale_);
    refresh();
}
void TileGrid::resize(int width,int height,double scale) {
    if (marquee_ && (width!=width_ || height!=height_ || scale!=scale_)) cancel();
    const bool visible=selectionInView();
    const auto anchor=size_t(firstRow_)*columns_;
    width_=std::max(0,width);
    height_=std::max(0,height);
    scale_=std::clamp(scale,0.25,8.0);
    gap_=px(6);
    // Reserve the scroll track so reaching the final row never changes wrapping.
    const int available=std::max(1,width_-px(8)-gap_);
    const int target=px(logicalWidth_);
    columns_=std::max(1,available/(target+gap_));
    cardWidth_=std::max(1,std::min(target,available-gap_));
    cardHeight_=px(logicalWidth_/2+48);
    rowStep_=cardHeight_+gap_;
    page_=std::max(1,(height_-gap_)/rowStep_);
    firstRow_=std::min(static_cast<int>(anchor/columns_),maxFirst());
    if (visible) reveal();
    updateEditor();
}
Id TileGrid::hit(int x,int y) const {
    if (x<gap_ || y<gap_ || x>=width_-px(8) || y>=height_) return 0;
    x-=gap_; y-=gap_;
    int col=x/(cardWidth_+gap_);
    if (col>=columns_ || x%(cardWidth_+gap_)>=cardWidth_ || y%rowStep_>=cardHeight_) return 0;
    const size_t index=(size_t(firstRow_)+y/rowStep_)*columns_+col;
    return index<model_.items.size() ? model_.items[index].id : 0;
}
void TileGrid::userSelect(Id id,bool toggle,bool range,bool ensureVisible) {
    const Id previous=selected_, previousAnchor=anchor_;
    const bool multiple=options_ && options_->multiple;
    bool modified=false;
    if (multiple && range && anchor_) {
        auto first=index_.at(anchor_), last=index_.at(id);
        if (first>last) std::swap(first,last);
        std::unordered_set<Id> next;
        if (toggle) next=selection_;
        for (auto i=first;i<=last;++i) next.insert(model_.items[i].id);
        modified=selection_!=next;
        selection_=std::move(next);
        selected_=id;
    } else if (multiple && toggle) {
        if (!selection_.erase(id)) {
            selection_.insert(id);
            selected_=id;
        } else if (selected_==id) {
            selected_=selection_.empty() ? 0 : selectedIds().front();
        }
        anchor_=selection_.empty() ? 0 : id;
        modified=true;
    } else {
        modified=selection_.size()!=1 || !selection_.count(id);
        selection_.clear();
        selection_.insert(id);
        selected_=anchor_=id;
    }
    if (ensureVisible) reveal();
    refresh();
    if ((modified || previous!=selected_ || previousAnchor!=anchor_) && changed) changed();
}
void TileGrid::press(TilePointer point,bool toggle,bool range,bool twice) {
    cancel();
    const int x=point.x,y=point.y;
    if (x>=width_-px(8) && maxFirst()>0) {
        firstRow_=int(double(std::clamp(y,0,std::max(0,height_-1)))/std::max(1,height_-1)*maxFirst());
        refresh();
        return;
    }
    auto id=hit(x,y);
    origin_=last_=point;
    if (!id) {
        if (options_ && options_->multiple && x>=0 && x<width_ && y>=0 && y<height_) {
            const auto mode=toggle ? BoxMode::toggle : range ? BoxMode::add : BoxMode::replace;
            marquee_=Marquee{mode,firstRow_};
        }
        return;
    }
    bool requestRename=false;
    if (twice && !range && !toggle && options_ && options_->onRenameRequest) {
        const auto label=visibleNameRect(id);
        requestRename=x>=label.x && x<label.x+label.w && y>=label.y && y<label.y+label.h;
    }
    pressed_=id;
    collapseOnRelease_=!toggle && !range && !twice && selection_.count(id) && selection_.size()>1;
    if (!collapseOnRelease_) userSelect(id,toggle,range,false);
    if (twice && !range && !toggle && selected_==id) {
        if (requestRename) {
            cancel();
            options_->onRenameRequest(id);
        } else if (activated) activated();
    }
}
bool TileGrid::pastThreshold(TilePointer point) const {
    return std::abs(static_cast<long long>(point.x)-origin_.x)>=px(5) ||
           std::abs(static_cast<long long>(point.y)-origin_.y)>=px(5);
}
TileGrid::BoxBounds TileGrid::boxBounds(TilePointer point) const {
    const int x=std::clamp(point.x,0,width_-1);
    const auto start=static_cast<long long>(marquee_->startRow)*rowStep_+origin_.y;
    const auto end=static_cast<long long>(firstRow_)*rowStep_+std::clamp(point.y,0,height_-1);
    return {std::min(origin_.x,x),std::max(origin_.x,x),std::min(start,end),std::max(start,end)};
}
bool TileGrid::intersectsBox(const BoxBounds& box,size_t index) const {
    const auto left=gap_+static_cast<int>(index%columns_)*(cardWidth_+gap_);
    const auto top=gap_+static_cast<long long>(index/columns_)*rowStep_;
    return left<=box.right && left+cardWidth_>box.left && top<=box.bottom && top+cardHeight_>box.top;
}
void TileGrid::finishBox(TilePointer point) {
    const bool active=marquee_->active || pastThreshold(point);
    const auto mode=marquee_->mode;
    if (!active && mode!=BoxMode::replace) {
        marquee_.reset();
        return;
    }
    auto next=mode==BoxMode::replace ? std::unordered_set<Id>{} : selection_;
    if (active) {
        const auto box=boxBounds(point);
        const auto begin=static_cast<size_t>(box.top/rowStep_)*columns_;
        const auto end=std::min(model_.items.size(),static_cast<size_t>(box.bottom/rowStep_+1)*columns_);
        for (auto i=begin;i<end;++i) {
            if (!intersectsBox(box,i)) continue;
            const Id id=model_.items[i].id;
            if (mode!=BoxMode::toggle || !next.erase(id)) next.insert(id);
        }
    }
    marquee_.reset();
    const bool modified=next!=selection_;
    selection_=std::move(next);
    if (!selection_.count(selected_)) selected_=selection_.empty() ? 0 : selectedIds().front();
    const auto oldAnchor=anchor_;
    if (mode==BoxMode::replace || !selection_.count(anchor_)) anchor_=selected_;
    refresh();
    if ((modified || oldAnchor!=anchor_) && changed) changed();
}
void TileGrid::move(TilePointer point) {
    if (marquee_) {
        last_=point;
        if (!marquee_->active && !pastThreshold(point)) return;
        marquee_->active=true;
        refresh();
        return;
    }
    if (!tracking() || !acceptsDrag()) return;
    last_=point;
    const auto target=hit(point.x,point.y);
    if (dragged_.empty()) {
        if (!selection_.count(pressed_) || !pastThreshold(point)) return;
        dragged_=selectedIds();
        collapseOnRelease_=false;
        hoverTarget_=target;
        refresh();
        options_->onDrag(TileDragPhase::begin,{dragged_,pressed_,target,point});
    } else if (target!=hoverTarget_) {
        hoverTarget_=target;
        refresh();
    }
}
void TileGrid::release(TilePointer point) {
    if (marquee_) { finishBox(point); return; }
    const Id source=pressed_, target=hit(point.x,point.y);
    const bool collapse=collapseOnRelease_ && source && source==target;
    auto ids=std::move(dragged_);
    dragged_.clear();
    pressed_=hoverTarget_=0;
    collapseOnRelease_=false;
    if (!ids.empty()) {
        refresh();
        options_->onDrag(TileDragPhase::drop,{std::move(ids),source,target,point});
    } else if (collapse) userSelect(source,false,false,false);
}
void TileGrid::cancel() {
    if (marquee_) {
        const bool redraw=marquee_->active;
        marquee_.reset();
        if (redraw) refresh();
        return;
    }
    const Id source=pressed_;
    auto ids=std::move(dragged_);
    dragged_.clear();
    pressed_=hoverTarget_=0;
    collapseOnRelease_=false;
    if (!ids.empty()) {
        refresh();
        options_->onDrag(TileDragPhase::cancel,{std::move(ids),source,0,last_});
    }
}
bool TileGrid::keyboardContext(const std::function<MenuPoint(int,int)>& toScreen) {
    if (!options_ || !options_->onContext) return false;
    cancel();
    reveal();
    auto label=selected_ ? visibleNameRect(selected_) : TileRect{};
    const int x=label.w>0 ? label.x : 0, y=label.h>0 ? label.y : 0;
    auto screen=toScreen(x,y);
    refresh();
    options_->onContext({selectedIds(),selected_,selected_,{x,y,screen.x,screen.y}});
    return true;
}
void TileGrid::context(TilePointer point) {
    if (!options_ || !options_->onContext) return;
    cancel();
    const Id target=hit(point.x,point.y);
    if (target && !selection_.count(target)) userSelect(target,false,false,false);
    options_->onContext({selectedIds(),target,target,point});
}
void TileGrid::scroll(double rows) {
    if (editId_) return;
    wheelRemainder_+=std::clamp(rows,-1000.,1000.);
    const int step=static_cast<int>(wheelRemainder_);
    wheelRemainder_-=step;
    const int next=static_cast<int>(std::clamp<long long>(static_cast<long long>(firstRow_)+step,0,maxFirst()));
    if (firstRow_!=next) { firstRow_=next; refresh(); }
}
void TileGrid::key(TileKey key,bool range) {
    if (tracking()) cancel();
    if (key==TileKey::enter) { if (selected_ && activated) activated(); return; }
    if (model_.items.empty()) return;
    long long i=selected_ ? index_.at(selected_) : 0;
    const long long last=static_cast<int>(model_.items.size())-1;
    if (key==TileKey::end) i=last;
    else if (key==TileKey::home) i=0;
    else if (selected_) {
        switch(key) {
        case TileKey::left: --i; break;
        case TileKey::right: ++i; break;
        case TileKey::up: i-=columns_; break;
        case TileKey::down: i+=columns_; break;
        case TileKey::pageUp: i-=static_cast<long long>(page_)*columns_; break;
        case TileKey::pageDown: i+=static_cast<long long>(page_)*columns_; break;
        default: break;
        }
    }
    userSelect(model_.items[size_t(std::clamp(i,0LL,last))].id,false,range,true);
}
void TileGrid::paint(const TilePainter& p,const Palette& colors,bool focused,double density) const {
    if (!width_ || !height_) return;
    p.fill({0,0,width_,height_},colors.background);
    const auto box=marquee_ && marquee_->active ? std::optional<BoxBounds>{boxBounds(last_)} : std::nullopt;
    size_t i=size_t(firstRow_)*columns_;
    for (int y=gap_;y<height_ && i<model_.items.size();y+=rowStep_) {
        for (int col=0;col<columns_ && i<model_.items.size();++col,++i) {
            const auto& item=model_.items[i];
            bool selected=selection_.count(item.id)!=0;
            if (box) {
                const bool inside=intersectsBox(*box,i);
                switch (marquee_->mode) {
                case BoxMode::replace: selected=inside; break;
                case BoxMode::add: selected=selected || inside; break;
                case BoxMode::toggle: selected=selected!=inside; break;
                }
            }
            const int x=gap_+col*(cardWidth_+gap_);
            const int height=std::min(cardHeight_,height_-y);
            p.fill({x,y,cardWidth_,height},selected ? colors.selection : colors.surface);
            const int inset=px(6),inner=cardWidth_-2*inset,line=px(18);
            if (inner<=0) continue;
            const auto name=nameRect(x,y);
            const int nameY=name.y;
            const int side=std::min(inner,nameY-y-2*inset);
            if (side>0 && y+inset<height_) {
                TileRect preview{x+(cardWidth_-side)/2,y+inset,side,side};
                const int requested=std::max(1,int(std::lround(side*density)));
                auto icon=model_.thumbnail ? model_.thumbnail(item.id,requested) : nullptr;
                auto raster=icon ? icon->rasterFor(requested) : nullptr;
                if (raster) {
                    const double ratio=double(side)/std::max(raster->width,raster->height);
                    const int w=std::max(1,int(std::lround(raster->width*ratio)));
                    const int h=std::max(1,int(std::lround(raster->height*ratio)));
                    p.image({preview.x+(side-w)/2,preview.y+(side-h)/2,w,h},*raster,
                            selected ? colors.selection : colors.surface);
                } else {
                    p.fill({preview.x+side/5,preview.y+side/12,std::max(1,side*3/5),std::max(1,side*5/6)},colors.border);
                    p.fill({preview.x+side/3,preview.y+side/2,std::max(1,side/3),px(2)},colors.surface);
                }
            }
            if (nameY<height_ && item.id!=editId_) p.text(name,item.name,selected ? colors.onSelection : colors.text);
            if (nameY+line<height_) p.text({x+inset,nameY+line,inner,line},item.caption,selected ? colors.onSelection : colors.muted);
            if (selected) p.fill({x,y,focused ? px(3) : px(2),height},colors.accent);
            if (item.id==hoverTarget_ && !selected) p.fill({x,y,cardWidth_,std::min(height,px(4))},colors.accent);
        }
    }
    if (box) {
        const auto offset=static_cast<long long>(firstRow_)*rowStep_;
        const int top=static_cast<int>(std::clamp(box->top-offset,0LL,static_cast<long long>(height_-1)));
        const int bottom=static_cast<int>(std::clamp(box->bottom-offset,0LL,static_cast<long long>(height_-1)));
        const int w=box->right-box->left+1,h=bottom-top+1;
        const int dx=std::min(w,px(1)),dy=std::min(h,px(1));
        p.fill({box->left,top,w,dy},colors.accent);
        p.fill({box->left,bottom-dy+1,w,dy},colors.accent);
        p.fill({box->left,top,dx,h},colors.accent);
        p.fill({box->right-dx+1,top,dx,h},colors.accent);
    }
    const int last=maxFirst();
    if (last) {
        const int thumb=std::min(height_,std::max(px(12),int(double(height_)*page_/(double(last)+page_))));
        const int top=int(double(height_-thumb)*firstRow_/last);
        p.fill({width_-px(5),top,px(4),thumb},colors.border);
    }
}
}
