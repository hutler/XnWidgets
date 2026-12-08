#include "tile_grid.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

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
void TileGrid::reveal() {
    if (selected_) {
        const int row=index_.at(selected_)/columns_;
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
    const bool visible=selectionInView();
    if (!model_.items.empty()) {
        auto anchor=next.find(model_.items[size_t(firstRow_)*columns_].id);
        if (anchor!=next.end()) firstRow_=anchor->second/columns_;
    }
    model_=std::move(items);
    index_=std::move(next);
    if (!index_.count(selected_)) selected_=0;
    firstRow_=std::clamp(firstRow_,0,maxFirst());
    if (visible) reveal();
    refresh();
    return true;
}
bool TileGrid::select(Id id) {
    if (id && !index_.count(id)) return false;
    selected_=id;
    reveal();
    refresh();
    return true;
}
void TileGrid::setTileWidth(int value) {
    logicalWidth_=std::clamp(value,64,320);
    resize(width_,height_,scale_);
    refresh();
}
void TileGrid::resize(int width,int height,double scale) {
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
}
Id TileGrid::hit(int x,int y) const {
    if (x<gap_ || y<gap_ || x>=width_-px(8) || y>=height_) return 0;
    x-=gap_; y-=gap_;
    int col=x/(cardWidth_+gap_);
    if (col>=columns_ || x%(cardWidth_+gap_)>=cardWidth_ || y%rowStep_>=cardHeight_) return 0;
    const size_t index=(size_t(firstRow_)+y/rowStep_)*columns_+col;
    return index<model_.items.size() ? model_.items[index].id : 0;
}
void TileGrid::userSelect(Id id,bool ensureVisible) {
    const bool notify=id!=selected_;
    selected_=id;
    if (ensureVisible) reveal();
    refresh();
    if (notify && changed) changed();
}
void TileGrid::click(int x,int y,bool twice) {
    if (x>=width_-px(8) && maxFirst()>0) {
        firstRow_=int(double(std::clamp(y,0,std::max(0,height_-1)))/std::max(1,height_-1)*maxFirst());
        refresh();
        return;
    }
    auto id=hit(x,y);
    if (!id) return;
    userSelect(id,false);
    if (twice && selected_==id && activated) activated();
}
void TileGrid::scroll(double rows) {
    wheelRemainder_+=std::clamp(rows,-1000.,1000.);
    const int step=static_cast<int>(wheelRemainder_);
    wheelRemainder_-=step;
    const int next=static_cast<int>(std::clamp<long long>(static_cast<long long>(firstRow_)+step,0,maxFirst()));
    if (firstRow_!=next) { firstRow_=next; refresh(); }
}
void TileGrid::key(TileKey key) {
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
    userSelect(model_.items[size_t(std::clamp(i,0LL,last))].id,true);
}
void TileGrid::paint(const TilePainter& p,const Palette& colors,bool focused,double density) const {
    if (!width_ || !height_) return;
    p.fill({0,0,width_,height_},colors.background);
    size_t i=size_t(firstRow_)*columns_;
    for (int y=gap_;y<height_ && i<model_.items.size();y+=rowStep_) {
        for (int col=0;col<columns_ && i<model_.items.size();++col,++i) {
            const auto& item=model_.items[i];
            const bool selected=item.id==selected_;
            const int x=gap_+col*(cardWidth_+gap_);
            const int height=std::min(cardHeight_,height_-y);
            p.fill({x,y,cardWidth_,height},selected ? colors.selection : colors.surface);
            const int inset=px(6),inner=cardWidth_-2*inset,line=px(18);
            if (inner<=0) continue;
            const int nameY=y+cardHeight_-2*line-inset;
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
            if (nameY<height_) p.text({x+inset,nameY,inner,line},item.name,selected ? colors.onSelection : colors.text);
            if (nameY+line<height_) p.text({x+inset,nameY+line,inner,line},item.caption,selected ? colors.onSelection : colors.muted);
            if (selected) p.fill({x,y,focused ? px(3) : px(2),height},colors.accent);
        }
    }
    const int last=maxFirst();
    if (last) {
        const int thumb=std::min(height_,std::max(px(12),int(double(height_)*page_/(double(last)+page_))));
        const int top=int(double(height_-thumb)*firstRow_/last);
        p.fill({width_-px(5),top,px(4),thumb},colors.border);
    }
}
}
