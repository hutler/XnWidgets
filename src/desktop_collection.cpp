#include "desktop_collection.hpp"
#include <algorithm>
#include <climits>
#include <cmath>

namespace xn::ui::detail {
namespace {
int lookup(const std::unordered_map<Id,int>& map,Id id) {
    auto it=map.find(id);
    return it==map.end() ? -1 : it->second;
}
bool indexRows(const TableModel& model,std::unordered_map<Id,int>& index) {
    if (model.rows<0 || !model.cell || model.columns.empty()) return false;
    if (!model.rowIds) return true;
    if (model.rowIds->size()!=size_t(model.rows)) return false;
    for (int i=0;i<model.rows;++i)
        if ((*model.rowIds)[i]<=0 || !index.emplace((*model.rowIds)[i],i).second) return false;
    return true;
}
template<class Find>
int survivor(int at,int count,Find find) {
    if (at<0 || at>=count) return -1;
    for (int i=at;i<count;++i) if (int target=find(i);target>=0) return target;
    for (int i=at-1;i>=0;--i) if (int target=find(i);target>=0) return target;
    return -1;
}
}
bool DesktopCollection::Tree::build(std::vector<TreeNode> rows,bool keyed) {
    if (rows.size()>INT_MAX) return false;
    nodes=std::move(rows); children.resize(nodes.size()); depth.resize(nodes.size()); expanded.resize(nodes.size());
    for (int i=0;i<int(nodes.size());++i) {
        const auto& n=nodes[i];
        if (n.parent < -1 || n.parent>=i || n.id<0 || (n.id && !index.emplace(n.id,i).second)) return false;
        (n.parent<0 ? roots : children[n.parent]).push_back(i);
        depth[i]=n.parent<0 ? 0 : depth[n.parent]+1;
    }
    if ((keyed || !index.empty()) && index.size()!=nodes.size()) return false;
    rebuild(); return true;
}
int DesktopCollection::Tree::rowWidth(int i) const {
    return int(std::min<int64_t>(INT_MAX,2LL*(depth[i]+1LL+(nodes[i].icon || nodes[i].expandedIcon))+int64_t(nodes[i].text.size())+1));
}
void DesktopCollection::Tree::rebuild() {
    widthUnits=0;
    visible.clear(); position.assign(nodes.size(),-1);
    std::vector<int> stack(roots.rbegin(),roots.rend());
    while (!stack.empty()) {
        int row=stack.back(); stack.pop_back();
        position[row]=int(visible.size()); visible.push_back(row);
        widthUnits=std::max(widthUnits,rowWidth(row));
        if (expanded[row]) stack.insert(stack.end(),children[row].rbegin(),children[row].rend());
    }
}
void DesktopCollection::Tree::revealParents(int row) {
    bool dirty=false;
    for (int p=row<0 ? -1 : nodes[row].parent;p>=0;p=nodes[p].parent)
        if (!expanded[p]) { expanded[p]=true; dirty=true; }
    if (dirty) rebuild();
}
bool DesktopCollection::initialize(const Widget& w) {
    type_=w.type; onContext=w.onContext;
    cellSelection.control=w.id;
    if (type_==Type::tree) {
        interaction_.options=w.treeOptions;
        if (!w.nodes || !tree_.build(*w.nodes,bool(w.treeOptions))) return false;
    } else if (type_==Type::table) {
        if (!w.table || !indexRows(*w.table,tableIndex_)) return false;
        table_=*w.table;
    } else if (type_==Type::list && w.options.size()<=INT_MAX) options_=w.options;
    else return false;
    select(w.selectedIndex); return true;
}
int DesktopCollection::count() const {
    return type_==Type::tree ? int(tree_.visible.size()) : type_==Type::table ? table_.rows : int(options_.size());
}
int DesktopCollection::position(int row) const { return type_==Type::tree && row>=0 ? tree_.position[row] : row; }
int DesktopCollection::rowAt(int pos) const { return pos<0 || pos>=count() ? -1 : type_==Type::tree ? tree_.visible[pos] : pos; }
int DesktopCollection::page() const { return std::max(1,(height_-header())/line_); }
int DesktopCollection::extent() const {
    if (type_==Type::table) {
        int64_t total=0;
        for (auto& col:table_.columns) total+=std::max(1L,std::lround(col.width*scale_));
        return int(std::min<int64_t>(INT_MAX,total));
    }
    return type_==Type::tree ? int(std::min<int64_t>(INT_MAX,int64_t(tree_.widthUnits)*line_/2)) : width_;
}
void DesktopCollection::clampScroll() {
    first_=std::clamp(first_,0,std::max(0,count()-page()));
    horizontal_=std::clamp(horizontal_,0,std::max(0,extent()-width_));
}
void DesktopCollection::resize(int w,int h,double scale) {
    if (w==width_ && h==height_ && scale_==scale) return;
    width_=w; height_=h; scale_=scale; line_=std::max(1,int(std::lround(22*scale))); clampScroll();
}
void DesktopCollection::reveal(int row) {
    if (row<0) return;
    if (type_==Type::tree) tree_.revealParents(row);
    int pos=position(row);
    if (pos<first_) first_=pos;
    else if (pos-first_>=page()) first_=pos-page()+1;
    clampScroll();
}
void DesktopCollection::select(int row) {
    const int limit=type_==Type::tree ? int(tree_.nodes.size()) : count();
    selected_=row>=0 && row<limit ? row : -1;
    if (interaction_.options) interaction_.single(selectedId());
    if (ranges()) cellSelection.point(selected_,cellSelection.column);
    reveal(selected_); redraw();
}
void DesktopCollection::userSelect(int row) {
    int old=selected_;
    const bool narrow=interaction_.selected.size()>1;
    select(row);
    if ((narrow || selected_!=old) && changed) changed();
}
bool DesktopCollection::selectId(Id id) {
    bool keyed=type_==Type::tree ? tree_.index.size()==tree_.nodes.size() : type_==Type::table && bool(table_.rowIds);
    if (!keyed) return false;
    int row=lookup(type_==Type::tree ? tree_.index : tableIndex_,id);
    if (id && row<0) return false;
    select(row); return true;
}
Id DesktopCollection::selectedId() const {
    if (selected_<0) return 0;
    if (type_==Type::tree) return tree_.nodes[selected_].id;
    return type_==Type::table && table_.rowIds ? (*table_.rowIds)[selected_] : 0;
}
std::optional<TreeViewport> DesktopCollection::viewport() const {
    if (type_!=Type::tree || tree_.index.size()!=tree_.nodes.size()) return {};
    TreeViewport result;
    for (int i=0;i<int(tree_.nodes.size());++i) if (tree_.expanded[i]) result.expandedIds.push_back(tree_.nodes[i].id);
    if (auto row=rowAt(first_);row>=0) result.firstVisibleId=tree_.nodes[row].id;
    result.horizontalOffset=int(std::lround(horizontal_/scale_)); return result;
}
bool DesktopCollection::restore(const TreeViewport& state) {
    if (type_!=Type::tree || tree_.index.size()!=tree_.nodes.size() || state.horizontalOffset<0) return false;
    tree_.expanded.assign(tree_.nodes.size(),false);
    for (auto id:state.expandedIds) if (int row=lookup(tree_.index,id); row>=0 && !tree_.children[row].empty()) tree_.expanded[row]=true;
    tree_.revealParents(selected_); tree_.rebuild();
    int row=lookup(tree_.index,state.firstVisibleId);
    while (row>=0 && tree_.position[row]<0) row=tree_.nodes[row].parent;
    if (row>=0) first_=tree_.position[row];
    horizontal_=int(std::min<double>(INT_MAX,std::round(state.horizontalOffset*scale_))); clampScroll(); redraw(); return true;
}
bool DesktopCollection::setNodes(std::vector<TreeNode> rows) {
    if (type_!=Type::tree || tree_.index.size()!=tree_.nodes.size()) return false;
    Tree next;
    if (!next.build(std::move(rows),true)) return false;
    for (int i=0;i<int(tree_.nodes.size());++i) if (tree_.expanded[i]) {
        int j=lookup(next.index,tree_.nodes[i].id);
        if (j>=0 && !next.children[j].empty()) next.expanded[j]=true;
    }
    int selection=-1;
    for (int i=selected_;i>=0 && selection<0;i=tree_.nodes[i].parent) selection=lookup(next.index,tree_.nodes[i].id);
    if (interaction_.options) {
        const Id fallback=selection<0 ? 0 : next.nodes[selection].id;
        selection=lookup(next.index,interaction_.survivor(next.index,fallback));
        interaction_.reconcile(next.index,selection<0 ? 0 : next.nodes[selection].id);
        if (editor.id && !next.index.count(editor.id)) editor.cancel();
    }
    next.revealParents(selection); next.rebuild();
    auto anchor=survivor(first_,count(),[&](int pos) {
        int i=lookup(next.index,tree_.nodes[tree_.visible[pos]].id);
        return i<0 ? -1 : next.position[i];
    });
    tree_=std::move(next); selected_=selection; first_=std::max(0,anchor); clampScroll();
    if (syncEditor) syncEditor();
    redraw(); return true;
}
bool DesktopCollection::setLabel(Id key,std::wstring value) {
    int row=lookup(tree_.index,key);
    if (row<0) return false;
    const auto previous=tree_.rowWidth(row);
    tree_.nodes[row].text=std::move(value);
    if (tree_.position[row]>=0) {
        const int next=tree_.rowWidth(row);
        if (previous==tree_.widthUnits && next<previous) {
            tree_.widthUnits=0;
            for (auto i:tree_.visible) tree_.widthUnits=std::max(tree_.widthUnits,tree_.rowWidth(i));
        } else tree_.widthUnits=std::max(tree_.widthUnits,next);
        clampScroll();
    }
    redraw(); return true;
}
bool DesktopCollection::setRows(TableRows rows) {
    if (type_!=Type::table || !table_.rowIds) return false;
    auto next=TableModel::keyed(table_.columns,std::move(rows));
    next.cells=table_.cells;
    next.transfer=table_.transfer;
    std::unordered_map<Id,int> index;
    if (!indexRows(next,index)) return false;
    auto find=[&](int i){return lookup(index,(*table_.rowIds)[i]);};
    selected_=survivor(selected_,count(),find); first_=std::max(0,survivor(first_,count(),find));
    if (ranges()) {
        cellSelection.dragging=false;
        if (*next.rowIds!=*table_.rowIds) cellSelection.point(selected_,cellSelection.column);
        else ++cellSelection.revision;
    }
    table_=std::move(next); tableIndex_=std::move(index); clampScroll();
    if (editor.id) {
        auto it=tableIndex_.find(editor.id);
        if (it==tableIndex_.end()) editor.cancel();
        else reveal(it->second);
        if (syncEditor) syncEditor();
    }
    redraw(); return true;
}
bool DesktopCollection::refreshRow(Id key) {
    int i=lookup(tableIndex_,key);
    if (i<0) return false;
    if (i>=first_ && i-first_<=page()) redraw();
    return true;
}
void DesktopCollection::scroll(double rows,double columns) {
    wheel_+=rows;
    const int delta=int(wheel_);
    wheel_-=delta;
    first_=int(std::clamp<int64_t>(int64_t(first_)+delta,0,INT_MAX));
    horizontal_=int(std::clamp<int64_t>(int64_t(horizontal_)+std::lround(columns*line_),0,INT_MAX));
    clampScroll(); redraw();
}
TileRect DesktopCollection::thumb() const {
    int track=std::max(0,height_-header()),travel=count()-page();
    if (travel<=0 || !track) return {};
    int h=std::min(track,std::max(line_/2,int(int64_t(track)*page()/count())));
    int w=std::min(width_,std::max(3,line_/3));
    return {width_-w,header()+int(int64_t(first_)*(track-h)/travel),w,h};
}
void DesktopCollection::toggle(int row) {
    if (tree_.children[row].empty()) return;
    tree_.expanded[row]=!tree_.expanded[row]; tree_.rebuild();
    bool hidden=selected_>=0 && position(selected_)<0;
    if (hidden) {
        selected_=row;
        if (interaction_.options) interaction_.single(selectedId());
    }
    clampScroll(); redraw(); if (hidden && changed) changed();
}
Id DesktopCollection::rowToken(int row) const {
    if (row<0) return 0;
    if (type_==Type::tree && tree_.nodes[row].id) return tree_.nodes[row].id;
    if (type_==Type::table && table_.rowIds) return (*table_.rowIds)[row];
    return -1-row; // Unkeyed collections have stable indices only.
}
std::wstring DesktopCollection::cellTip(int x,int y) const {
    if (!table_.cells || y<header() || x<0 || x>=width_ || y>=height_) return {};
    auto row=rowAt(first_+(y-header())/line_);
    int64_t right=-horizontal_;
    for (int c=0;c<int(table_.columns.size());++c) {
        right+=std::max(1L,std::lround(table_.columns[c].width*scale_));
        if (x<right) return describeCell(table_,row,c).tooltip;
    }
    return {};
}
TileRect DesktopCollection::cellBounds() const {
    if (interaction_.options) {
        const int row=lookup(tree_.index,editor.id);
        if (row<0 || position(row)<0) return {};
        const auto& node=tree_.nodes[row];
        const int x=std::max(0,(tree_.depth[row]+1+bool(node.icon || node.expandedIcon))*line_-horizontal_);
        return {x,(position(row)-first_)*line_,std::max(0,width_-x-2),line_};
    }
    auto it=tableIndex_.find(editor.id);
    if (it==tableIndex_.end()) return {};
    int x=-horizontal_;
    for (int c=0;c<=editor.column;++c) {
        int w=std::max(1L,std::lround(table_.columns[c].width*scale_));
        if (c==editor.column) return {x,header()+(it->second-first_)*line_,w,line_};
        x+=w;
    }
    return {};
}
bool DesktopCollection::editCell(Id id,int column) {
    if (interaction_.options) {
        const int row=lookup(tree_.index,id);
        if (row<0 || !interaction_.beginName(editor,id,tree_.nodes[row].text)) return false;
        reveal(row);
        horizontal_+=std::max(0,cellBounds().x+std::min(width_,4*line_)-width_);
        clampScroll(); redraw(); return true;
    }
    auto it=tableIndex_.find(id);
    if (it==tableIndex_.end() || !table_.cells) return false;
    if (column<0) {
        if (ranges() && editCell(id,cellSelection.column)) return true;
        for (int c=0;c<int(table_.columns.size());++c) if (editCell(id,c)) return true;
        return false;
    }
    if (!editor.begin(table_,it->second,column)) return false;
    reveal(it->second);
    auto r=cellBounds();
    horizontal_+=r.x<0 ? r.x : std::max(0,r.x+r.w-width_);
    clampScroll();redraw();
    return true;
}
bool DesktopCollection::submitCell(std::wstring text,int step) {
    auto id=editor.id;
    auto col=editor.column;
    if (interaction_.options) {
        if (!editor.submit(text)) return false;
        setLabel(id,std::move(text));
        return true;
    }
    if (!editor.submit(std::move(text))) return false;
    if (step && tableIndex_.count(id)) {
        for (int c=col+step;c>=0 && c<int(table_.columns.size());c+=step)
            if (editCell(id,c)) break;
    }
    redraw();
    return true;
}
bool DesktopCollection::beginRename(Id id) {
    if (!openEditor || !interaction_.options || !editCell(id,-1)) return false;
    openEditor();
    return editor.id!=0;
}
bool DesktopCollection::selectIds(const std::vector<Id>& ids) {
    if (!interaction_.select(ids,tree_.index)) return false;
    selected_=lookup(tree_.index,interaction_.primary);
    reveal(selected_); redraw(); return true;
}
std::vector<Id> DesktopCollection::visibleIds() const {
    std::vector<Id> ids;
    ids.reserve(tree_.visible.size());
    for (int row:tree_.visible) ids.push_back(tree_.nodes[row].id);
    return ids;
}
void DesktopCollection::selectionChanged(bool ensureVisible) {
    selected_=lookup(tree_.index,interaction_.primary);
    if (ensureVisible) reveal(selected_);
    redraw();
    if (changed) changed();
}
Id DesktopCollection::hitTree(int x,int y) const {
    if (x<0 || x>=width_ || y<0 || y>=height_) return 0;
    return rowToken(rowAt(first_+y/line_));
}
int DesktopCollection::columnAt(int x) const {
    int64_t edge=-horizontal_;
    for (int c=0;c<int(table_.columns.size());++c) {
        edge+=std::max(1L,std::lround(table_.columns[c].width*scale_));
        if (x<edge) return c;
    }
    return -1;
}
void DesktopCollection::selectCell(int row,int col,bool extend) {
    if (row<0 || col<0 || col>=int(table_.columns.size())) return;
    const bool notify=row!=selected_;
    selected_=row;
    cellSelection.point(row,col,extend);
    reveal(row);
    int64_t left=0;
    for (int i=0;i<col;++i) left+=std::max(1L,std::lround(table_.columns[i].width*scale_));
    const int64_t w=std::max(1L,std::lround(table_.columns[col].width*scale_));
    if (left<horizontal_ || left+w>int64_t(horizontal_)+width_) {
        const auto offset=(left<horizontal_ || w>=width_) ? left : left+w-width_;
        horizontal_=int(std::min<int64_t>(INT_MAX,offset));
    }
    clampScroll();
    redraw();
    if (notify && changed) changed();
}
void DesktopCollection::press(int x,int y,bool twice,bool toggleKey,bool range) {
    const Id previous=clickTarget_;
    clickTarget_=0;
    if (y<header() || x<0 || x>=width_ || y>=height_) return;
    auto t=thumb();
    if (t.w && x>=t.x) {
        if (y>=t.y && y<t.y+t.h) thumbInset_=y-t.y;
        else scroll(y<t.y ? -page() : page());
        return;
    }
    int row=rowAt(first_+(y-header())/line_);
    const bool branch=row>=0 && type_==Type::tree && !tree_.children[row].empty();
    if (twice) {
        // The first click may have sorted, removed or scrolled the target away.
        if (!previous || previous!=rowToken(row) || row!=selected_) return;
        if (table_.cells) {
            int edge=-horizontal_;
            for (int col=0;col<int(table_.columns.size());++col) {
                edge+=std::max(1L,std::lround(table_.columns[col].width*scale_));
                if (x<edge) {
                    if (editCell(previous,col)) return;
                    break;
                }
            }
        }
        if (branch) toggle(row);
        else if (activated) activated();
        return;
    }
    if (branch && (x+horizontal_)/line_==tree_.depth[row]) { toggle(row); return; }
    clickTarget_=rowToken(row);
    if (ranges()) {
        int col=columnAt(x);
        if (row>=0 && col>=0) {
            cellSelection.dragging=true;
            selectCell(row,col,range);
        }
        return;
    }
    if (interaction_.options) {
        if (interaction_.press(clickTarget_,x,y,toggleKey,range,range?visibleIds():std::vector<Id>{}))
            selectionChanged(false);
        return;
    }
    // Keep a partially visible row under the pointer until the gesture is complete.
    if (row!=selected_) {
        selected_=row;
        redraw();
        if (changed) changed();
    }
}
bool DesktopCollection::cancelPress() {
    const bool active=interaction_.pressed || thumbInset_>=0 || cellSelection.dragging;
    cellSelection.dragging=false;
    thumbInset_=-1; interaction_.cancel();
    if (active) redraw();
    return active;
}
void DesktopCollection::release(int x,int y) {
    thumbInset_=-1;
    if (cellSelection.dragging) { move(y,x); cellSelection.dragging=false; return; }
    if (!interaction_.pressed) return;
    if (interaction_.release(*this,hitTree(x,y),tree_.nodes,tree_.index)) selectionChanged(false);
    else redraw();
}
void DesktopCollection::move(int y,int x) {
    if (cellSelection.dragging) {
        auto col=columnAt(x);
        int pos=y<header() ? first_-1 : first_+(y-header())/line_;
        if (count()) selectCell(std::clamp(pos,0,count()-1),col<0 ? int(table_.columns.size())-1 : col,true);
        return;
    }
    if (interaction_.pressed) {
        const auto old=interaction_.target;
        interaction_.move(hitTree(x,y),x,y,std::max(3,line_/5));
        if (old!=interaction_.target) redraw();
        return;
    }
    auto t=thumb();
    int travel=height_-header()-t.h;
    if (thumbInset_>=0 && travel>0) {
        first_=int(int64_t(std::clamp(y-header()-thumbInset_,0,travel))*(count()-page())/travel);
        clampScroll(); redraw();
    }
}
void DesktopCollection::context(TilePointer p,bool keyboard) {
    if (!keyboard && p.y>=header()) {
        int row=rowAt(first_+(p.y-header())/line_);
        if (row>=0 && !interaction_.contains(rowToken(row))) userSelect(row);
    }
    if (onContext) onContext({p.screenX,p.screenY});
}
void DesktopCollection::key(TileKey k,bool range) {
    int pos=position(selected_);
    if (k==TileKey::enter) {if (selected_>=0 && activated) activated(); return;}
    if (k==TileKey::left || k==TileKey::right) {
        if (ranges()) { selectCell(pos,cellSelection.column+(k==TileKey::left?-1:1),range); return; }
        if (type_!=Type::tree) {scroll(0,k==TileKey::left?-1:1); return;}
        if (selected_<0) return;
        bool right=k==TileKey::right;
        if (!tree_.children[selected_].empty() && tree_.expanded[selected_]!=right) toggle(selected_);
        else if (right && !tree_.children[selected_].empty()) userSelect(tree_.children[selected_].front());
        else if (!right && tree_.nodes[selected_].parent>=0) userSelect(tree_.nodes[selected_].parent);
        return;
    }
    if (!count()) return;
    if (k==TileKey::home) pos=0;
    else if (k==TileKey::end) pos=count()-1;
    else pos+=(k==TileKey::down ? 1 : k==TileKey::up ? -1 : k==TileKey::pageUp ? -page() : page());
    const int row=rowAt(std::clamp(pos,0,count()-1));
    if (ranges()) { selectCell(row,cellSelection.column,range); return; }
    if (range && interaction_.options) {
        if (interaction_.choose(rowToken(row),false,true,visibleIds())) selectionChanged(true);
    } else userSelect(row);
}
void DesktopCollection::paint(const TilePainter& p,const Palette& colors,bool focus,double density) const {
    p.fill({0,0,width_,height_},colors.background);
    auto cells=[&](int row,int y,Color ink) {
        int64_t x=-horizontal_;
        for (int col=0;col<int(table_.columns.size()) && x<width_;++col) {
            int w=std::max(1L,std::lround(table_.columns[col].width*scale_));
            if (x+w>0) {
                auto cell=describeCell(table_,row,col);
                const bool highlighted=ranges() && cellSelection.range().contains(row,col);
                if (highlighted) p.fill({int(x),y,w,line_},colors.selection);
                else if (cell.background && (ranges() || row!=selected_)) p.fill({int(x),y,w,line_},*cell.background);
                auto text=row<0 ? table_.columns[col].title : table_.cell(row,col);
                if (cell.kind==CellKind::check) text=text==L"1" ? L"\u2611" : L"\u2610";
                p.text({int(x)+3,y,std::max(0,w-6),line_},text,
                       highlighted ? colors.onSelection : !ranges() && row==selected_ ? ink : cell.foreground.value_or(ink));
            }
            x+=w;
        }
    };
    if (type_==Type::table) {p.fill({0,0,width_,line_},colors.surface); cells(-1,0,colors.text);}
    for (int pos=first_,y=header();pos<count() && y<height_;++pos,y+=line_) {
        const int row=rowAt(pos);
        bool sel=interaction_.options ? interaction_.contains(rowToken(row)) : !ranges() && row==selected_;
        Color bg=sel ? colors.selection : colors.background, ink=sel ? colors.onSelection : colors.text;
        if (sel) p.fill({0,y,width_,line_},bg);
        if (type_==Type::table) {cells(row,y,ink); continue;}
        if (type_==Type::list) {p.text({3,y,width_,line_},options_[row],ink); continue;}
        int left=tree_.depth[row]*line_-horizontal_;
        auto& n=tree_.nodes[row];
        if (interaction_.target && n.id==interaction_.target)
            p.fill({0,y+line_-2,width_,2},colors.accent);
        if (!tree_.children[row].empty()) p.text({left,y,line_,line_},tree_.expanded[row]?L"▾":L"▸",ink);
        left+=line_;
        auto icon=tree_.expanded[row] && n.expandedIcon ? n.expandedIcon : n.icon;
        int side=std::max(1,line_-4);
        if (icon) {
            if (auto* image=icon->rasterFor(int(side*density));image && left+side>0 && left<width_) p.image({left,y+2,side,side},*image,bg);
            left+=line_;
        }
        if (left<width_) p.text({left,y,width_-left,line_},n.text,ink);
    }
    auto t=thumb();
    if (t.w) p.fill(t,colors.muted);
    Color border=focus ? colors.accent : colors.border;
    p.fill({0,0,width_,1},border); p.fill({0,height_-1,width_,1},border);
    p.fill({0,0,1,height_},border); p.fill({width_-1,0,1,height_},border);
}
}

namespace xn::ui::detail {
std::shared_ptr<CollectionPeer> mountCollection() {
    return std::make_shared<DesktopCollection>();
}
}
