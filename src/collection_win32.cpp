#include "collection_win32.hpp"
#include "icon_win32.hpp"
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <climits>

namespace xn::ui::win32 {
namespace {
bool indexTableRows(const TableModel& model, std::unordered_map<Id,int>& index) {
    if (!model.rowIds) return true;
    if (model.rows < 0 || model.rowIds->size() != static_cast<size_t>(model.rows)) return false;
    index.reserve(model.rows);
    for (int i = 0; i < model.rows; ++i) {
        const Id id = (*model.rowIds)[i];
        if (id <= 0 || !index.emplace(id,i).second) return false;
    }
    return true;
}

int survivingRow(const std::vector<Id>& old, int row, const std::unordered_map<Id,int>& next) {
    if (row < 0 || static_cast<size_t>(row) >= old.size() || next.empty()) return -1;
    for (size_t i = row; i < old.size(); ++i) {
        auto it = next.find(old[i]);
        if (it != next.end()) return it->second;
    }
    for (int i = row - 1; i >= 0; --i) {
        auto it = next.find(old[i]);
        if (it != next.end()) return it->second;
    }
    return -1;
}

// A 32-bit image list uses premultiplied BGRA. Preserve aspect ratio and leave padding transparent.
HBITMAP treeBitmap(const IconRaster& image, int side) {
    const int longest = std::max(image.width, image.height);
    const int width = std::max(1, MulDiv(side, image.width, longest));
    const int height = std::max(1, MulDiv(side, image.height, longest));
    return iconBitmap(image, side, width, height);
}
}

Collection::~Collection() {
    if (images_) ImageList_Destroy(images_);
}

int Collection::TreeItems::index(Id id) const {
    const auto it = byId.find(id);
    return it == byId.end() ? -1 : it->second;
}

bool Collection::TreeItems::prepare(std::shared_ptr<std::vector<TreeNode>> source, bool requireIds) {
    if (!source || source->size() > INT_MAX) return false;
    nodes = std::move(source);
    children.resize(nodes->size());
    handles.resize(nodes->size());
    auto remember = [&](const std::shared_ptr<const Icon>& icon) {
        if (icon && icon->rasterFor(16) &&
            iconIndices.emplace(icon.get(), static_cast<int>(icons.size())).second) icons.push_back(icon.get());
    };
    for (int i = 0; i < static_cast<int>(nodes->size()); ++i) {
        const auto& node = (*nodes)[i];
        if (node.parent < -1 || node.parent >= i || node.id < 0) return false;
        if (node.id && !byId.emplace(node.id,i).second) return false;
        (node.parent < 0 ? roots : children[node.parent]).push_back(i);
        remember(node.icon);
        remember(node.expandedIcon);
    }
    return (!requireIds && byId.empty()) || byId.size() == nodes->size();
}

bool Collection::sizeImages(const TreeItems& tree, int pixels) {
    if (imageSize_ == pixels && tree.icons == tree_.icons) return true;
    HIMAGELIST next = nullptr;
    if (!tree.icons.empty()) {
        next = ImageList_Create(pixels, pixels, ILC_COLOR32, static_cast<int>(tree.icons.size()), 1);
        if (!next) return false;
        for (const auto* icon : tree.icons) {
            HBITMAP bitmap = treeBitmap(*icon->rasterFor(pixels), pixels);
            const int index = bitmap ? ImageList_Add(next, bitmap, nullptr) : -1;
            if (bitmap) DeleteObject(bitmap);
            if (index < 0) { ImageList_Destroy(next); return false; }
        }
    }
    TreeView_SetImageList(window_, next, TVSIL_NORMAL);
    if (images_) ImageList_Destroy(images_);
    images_ = next;
    imageSize_ = pixels;
    return true;
}

bool Collection::initialize(HWND window, Widget& w) {
    window_ = window;
    widget_ = &w;
    cells_.owner=owner;
    cells_.control=w.id;
    if (w.type == Type::tree) {
        interaction_.options=w.treeOptions;
        if (!w.nodes || !tree_.prepare(std::make_shared<std::vector<TreeNode>>(*w.nodes),bool(w.treeOptions)) ||
            !tree_.insert(window_,TVI_ROOT,tree_.roots)) return false;
        w.nodes = tree_.nodes;
        count_ = static_cast<int>(w.nodes->size());
    } else {
        if (w.type == Type::table && (!w.table || w.table->columns.empty() || !w.table->cell ||
                                      w.table->rows < 0 || w.table->columns.size() > INT_MAX ||
                                      !indexTableRows(*w.table,tableIndex_))) return false;
        if (w.options.size() > INT_MAX) return false;
        count_ = w.table ? w.table->rows : static_cast<int>(w.options.size());
        ListView_SetExtendedListViewStyle(window_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER |
            (w.table && w.table->cells ? LVS_EX_INFOTIP : 0));
        const int columns = w.table ? static_cast<int>(w.table->columns.size()) : 1;
        for (int i = 0; i < columns; ++i) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH;
            column.pszText = const_cast<wchar_t*>(w.table ? w.table->columns[i].title.c_str() : L"");
            column.cx = 100;
            if (ListView_InsertColumn(window_, i, &column) < 0) return false;
        }
        if (!ListView_SetItemCountEx(window_, count_, LVSICF_NOSCROLL)) return false;
    }
    select(w.selectedIndex);
    return SetWindowSubclass(window_,input,1,reinterpret_cast<DWORD_PTR>(this))!=FALSE;
}

Id Collection::rowToken(int row) const {
    if (row<0 || row>=count_) return 0;
    if (widget_->type==Type::tree && (*tree_.nodes)[row].id) return (*tree_.nodes)[row].id;
    if (widget_->table && widget_->table->rowIds) return (*widget_->table->rowIds)[row];
    return -1-row;
}

int Collection::hit(POINT point) const {
    if (widget_->type==Type::tree) {
        TVHITTESTINFO info{};
        info.pt=point;
        auto item=TreeView_HitTest(window_,&info);
        const UINT mask=TVHT_ONITEM | (interaction_.options ? TVHT_ONITEMRIGHT : 0);
        return (info.flags&mask) ? indexOf(item) : -1;
    }
    LVHITTESTINFO info{};
    info.pt=point;
    return ListView_SubItemHitTest(window_,&info);
}

bool Collection::openCell(int row,int column) {
    if (field_ || !edit_.begin(*widget_->table,row,column)) return false;
    return createEditor();
}

bool Collection::beginRename(Id id) {
    const int row=tree_.index(id);
    if (field_ || row<0 || !IsWindowVisible(window_) || !IsWindowEnabled(window_) ||
        !interaction_.beginName(edit_,id,(*tree_.nodes)[row].text)) return false;
    if (!revealParents(row)) { edit_.cancel(); return false; }
    return createEditor();
}

bool Collection::createEditor() {
    auto kind=edit_.cell.kind;
    bool combo=kind==CellKind::choice, check=kind==CellKind::check;
    DWORD style=WS_CHILD|WS_VISIBLE|(combo ? CBS_DROPDOWNLIST|WS_VSCROLL : check ? BS_AUTOCHECKBOX : ES_AUTOHSCROLL);
    field_=CreateWindowExW(0,combo ? WC_COMBOBOXW : check ? WC_BUTTONW : WC_EDITW,
        check || combo ? L"" : edit_.value.c_str(),style,0,0,1,1,window_,nullptr,GetModuleHandleW(nullptr),nullptr);
    if (!field_) { edit_.cancel();return false; }
    SetWindowSubclass(field_,cellProc,2,reinterpret_cast<DWORD_PTR>(this));
    SendMessageW(field_,WM_SETFONT,SendMessageW(window_,WM_GETFONT,0,0),TRUE);
    if (combo) {
        for (auto& option:edit_.cell.options) {
            auto i=SendMessageW(field_,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(option.c_str()));
            if (option==edit_.value) SendMessageW(field_,CB_SETCURSEL,i,0);
        }
    } else if (check) SendMessageW(field_,BM_SETCHECK,edit_.value==L"1" ? BST_CHECKED : BST_UNCHECKED,0);
    positionCell(true);
    if (!field_) return false;
    SetFocus(field_);
    if (!combo && !check) SendMessageW(field_,EM_SETSEL,0,-1);
    return true;
}
void Collection::positionCell(bool reveal) {
    if (!field_) return;
    RECT area{};
    GetClientRect(window_,&area);
    if (interaction_.options) {
        const int row=tree_.index(edit_.id);
        if (row<0 || !tree_.handles[row]) { endCell(true); return; }
        const auto item=tree_.handles[row];
        if (reveal) TreeView_EnsureVisible(window_,item);
        RECT label{};
        if (!TreeView_GetItemRect(window_,item,&label,TRUE) || label.bottom<=0 || label.top>=area.bottom) {
            endCell(true); return;
        }
        label.left=std::clamp<LONG>(label.left,0,std::max(0L,area.right-60));
        placeEditor(label,area,std::max(1L,area.right-label.left-2));
        return;
    }
    auto it=tableIndex_.find(edit_.id);
    if (it==tableIndex_.end()) {endCell(true);return;}
    RECT r{};
    if (reveal) ListView_EnsureVisible(window_,it->second,FALSE);
    if (!ListView_GetSubItemRect(window_,it->second,edit_.column,LVIR_BOUNDS,&r)) return;
    const int width=ListView_GetColumnWidth(window_,edit_.column);
    if (reveal && (r.left<0 || r.left+width>area.right)) {
        ListView_Scroll(window_,r.left<0 || width>area.right ? r.left : r.left+width-area.right,0);
        ListView_GetSubItemRect(window_,it->second,edit_.column,LVIR_BOUNDS,&r);
    }
    placeEditor(r,area,width);
}
void Collection::placeEditor(RECT r,RECT area,int width) {
    const int h=r.bottom-r.top;
    SetWindowPos(field_,HWND_TOP,r.left,r.top,width,edit_.cell.kind==CellKind::choice ? 8*h : h,SWP_NOACTIVATE);
    if (!edit_.error.empty()) {
        if (!note_) note_=CreateWindowExW(0,WC_STATICW,nullptr,WS_CHILD|WS_VISIBLE|SS_CENTER|SS_CENTERIMAGE,
            0,0,0,0,window_,nullptr,GetModuleHandleW(nullptr),nullptr);
        SetWindowTextW(note_,edit_.error.c_str());
        SetWindowPos(note_,HWND_TOP,0,r.bottom+h<=area.bottom ? r.bottom : r.top-h,area.right,h,SWP_NOACTIVATE);
    }
}
void Collection::endCell(bool restore) {
    auto field=field_;
    field_=nullptr;composing_=false;
    edit_.cancel();
    if (note_) {DestroyWindow(note_);note_=nullptr;}
    if (field) {
        RemoveWindowSubclass(field,cellProc,2);
        if (restore && GetFocus()==field) SetFocus(window_);
        DestroyWindow(field);
    }
}
void Collection::commitCell(int step) {
    auto id=edit_.id;
    int col=edit_.column;
    std::wstring draft(GetWindowTextLengthW(field_)+1,L'\0');
    draft.resize(GetWindowTextW(field_,draft.data(),int(draft.size())));
    if (edit_.cell.kind==CellKind::check) draft=SendMessageW(field_,BM_GETCHECK,0,0)==BST_CHECKED ? L"1" : L"0";
    if (interaction_.options) {
        if (!edit_.submit(draft)) {positionCell(true);return;}
        setTreeText(id,std::move(draft));
        endCell(true);
        if (step) SendMessageW(GetAncestor(window_,GA_ROOT),WM_NEXTDLGCTL,step<0,FALSE);
        return;
    }
    if (!edit_.submit(std::move(draft))) {positionCell(true);return;}
    endCell(true);
    refreshTableRow(id);
    if (!step) return;
    auto it=tableIndex_.find(id);
    if (it!=tableIndex_.end())
        for (int c=col+step;c>=0 && c<int(widget_->table->columns.size());c+=step)
            if (openCell(it->second,c)) return;
    SendMessageW(GetAncestor(window_,GA_ROOT),WM_NEXTDLGCTL,step<0,FALSE);
}
LRESULT CALLBACK Collection::cellProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data) {
    auto& owner=*reinterpret_cast<Collection*>(data);
    if (msg==WM_NCDESTROY) { RemoveWindowSubclass(w,cellProc,id);owner.field_=nullptr; }
    if (msg==WM_IME_STARTCOMPOSITION) owner.composing_=true;
    if (msg==WM_IME_ENDCOMPOSITION) owner.composing_=false;
    if (msg==WM_KILLFOCUS && IsWindow(w) && !IsChild(w,reinterpret_cast<HWND>(wp))) {
        owner.endCell(false);return 0;
    }
    if (!owner.composing_ && (wp==VK_ESCAPE || wp==VK_RETURN || wp==VK_TAB)) {
        if (msg==WM_GETDLGCODE && lp) return DLGC_WANTMESSAGE;
        if (msg==WM_CHAR) return 0;
        if (msg==WM_KEYDOWN) {
            if (wp==VK_ESCAPE) owner.endCell(true);
            else owner.commitCell(wp==VK_TAB ? (GetKeyState(VK_SHIFT)<0 ? -1 : 1) : 0);
            return 0;
        }
    }
    return DefSubclassProc(w,msg,wp,lp);
}

std::vector<Id> Collection::visibleIds() const {
    std::vector<Id> ids;
    for (auto item=TreeView_GetRoot(window_);item;item=TreeView_GetNextVisible(window_,item))
        ids.push_back(rowToken(indexOf(item)));
    return ids;
}

void Collection::syncPrimary(bool notify) {
    selectRow(tree_.index(interaction_.primary));
    InvalidateRect(window_,nullptr,FALSE);
    if (notify && changed) changed();
}

bool Collection::selectIds(const std::vector<Id>& ids) {
    if (!interaction_.select(ids,tree_.byId)) return false;
    cancelPress();
    syncPrimary(false);
    return true;
}

void Collection::cancelPress() {
    interaction_.cancel();
    TreeView_SelectDropTarget(window_,nullptr);
    if (GetCapture()==window_) ReleaseCapture();
}

namespace {
void writeClipboard(HWND window,const std::wstring& value) {
    const size_t bytes=(value.size()+1)*sizeof(wchar_t);
    HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if (!memory) return;
    if (auto* data=GlobalLock(memory)) {
        CopyMemory(data,value.c_str(),bytes);
        GlobalUnlock(memory);
        if (OpenClipboard(window)) {
            if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,memory)) memory=nullptr;
            CloseClipboard();
        }
    }
    if (memory) GlobalFree(memory);
}
std::optional<std::wstring> readClipboard(HWND window) {
    if (!OpenClipboard(window)) return {};
    std::optional<std::wstring> text;
    if (auto memory=GetClipboardData(CF_UNICODETEXT)) {
        const auto size=GlobalSize(memory)/sizeof(wchar_t);
        if (auto data=static_cast<const wchar_t*>(GlobalLock(memory))) {
            const auto length=wcsnlen(data,size);
            if (length<size && length<=16*1024*1024) text.emplace(data,length);
            GlobalUnlock(memory);
        }
    }
    CloseClipboard();
    return text;
}
}

void Collection::selectCell(int row,int col,bool extend) {
    if (row<0 || row>=count_ || col<0 || col>=int(widget_->table->columns.size())) return;
    const bool notify=row!=selected();
    cells_.point(row,col,extend);
    if (notify) selectRow(row);
    RECT area{},r{};
    GetClientRect(window_,&area);
    if (ListView_GetSubItemRect(window_,row,col,LVIR_BOUNDS,&r)) {
        const int w=ListView_GetColumnWidth(window_,col);
        if (r.left<0 || r.left+w>area.right)
            ListView_Scroll(window_,r.left<0 || w>area.right ? r.left : r.left+w-area.right,0);
    }
    InvalidateRect(window_,nullptr,FALSE);
    if (notify && changed) changed();
}

bool Collection::tableInput(UINT msg,WPARAM wp,LPARAM lp) {
    const bool key=msg==WM_KEYDOWN && !field_;
    const bool ctrl=key && GetKeyState(VK_CONTROL)<0;
    if (msg==WM_COPY || (ctrl && wp=='C')) {
        if (auto text=cells_.copy(*widget_->table)) writeClipboard(window_,*text);
        return true;
    }
    if (msg==WM_PASTE || (ctrl && wp=='V')) {
        auto text=readClipboard(window_);
        if (text) {
            auto result=cells_.paste(*widget_->table,*text);
            if (result && *result) InvalidateRect(window_,nullptr,FALSE);
        }
        return true;
    }
    if (key && wp==VK_F2 && openCell(cells_.row,cells_.column)) return true;
    if (key && ((wp>=VK_LEFT && wp<=VK_DOWN) || (wp>=VK_PRIOR && wp<=VK_HOME)) && count_) {
        int row=cells_.row,col=cells_.column;
        const int page=std::max(1,ListView_GetCountPerPage(window_));
        switch (wp) {
        case VK_LEFT: --col;break;
        case VK_RIGHT: ++col;break;
        case VK_UP: --row;break;
        case VK_DOWN: ++row;break;
        case VK_HOME: row=0;break;
        case VK_END: row=count_-1;break;
        case VK_PRIOR: row=std::max(0,row-page);break;
        case VK_NEXT: row+=std::min(page,count_-1-std::max(0,row));break;
        }
        selectCell(std::clamp(row,0,count_-1),col,GetKeyState(VK_SHIFT)<0);
        return true;
    }
    if (msg==WM_LBUTTONDOWN || (cells_.dragging && msg==WM_MOUSEMOVE)) {
        LVHITTESTINFO hit{};
        hit.pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        const int row=ListView_SubItemHitTest(window_,&hit);
        if (row>=0 && hit.iSubItem>=0) {
            if (msg==WM_LBUTTONDOWN) {
                SetFocus(window_);
                clickTarget_=rowToken(row);
                cells_.dragging=true;
                SetCapture(window_);
            }
            selectCell(row,hit.iSubItem,msg==WM_MOUSEMOVE || (wp&MK_SHIFT));
        }
        return true;
    }
    if (cells_.dragging && (msg==WM_LBUTTONUP || msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE ||
                            msg==WM_KILLFOCUS || (key && wp==VK_ESCAPE))) {
        cells_.dragging=false;
        if (GetCapture()==window_) ReleaseCapture();
        return msg==WM_LBUTTONUP || key;
    }
    return false;
}

void Collection::drawTableRow(NMLVCUSTOMDRAW& draw) const {
    const int row=int(draw.nmcd.dwItemSpec);
    if (row<0 || row>=count_) return;
    const auto& model=*widget_->table;
    HDC dc=draw.nmcd.hdc;
    const int saved=SaveDC(dc);
    SetBkMode(dc,TRANSPARENT);
    const auto range=cells_.range();
    for (int col=0;col<int(model.columns.size());++col) {
        RECT r{};
        if (!ListView_GetSubItemRect(window_,row,col,LVIR_BOUNDS,&r)) continue;
        r.right=r.left+ListView_GetColumnWidth(window_,col);
        if (!RectVisible(dc,&r)) continue;
        const auto cell=detail::describeCell(model,row,col);
        const bool picked=range.contains(row,col);
        auto bg=picked ? GetSysColor(COLOR_HIGHLIGHT) :
            cell.background ? native(*cell.background) : ListView_GetBkColor(window_);
        auto ink=picked ? GetSysColor(COLOR_HIGHLIGHTTEXT) :
            cell.foreground ? native(*cell.foreground) : ListView_GetTextColor(window_);
        SetDCBrushColor(dc,bg);
        FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        if (row==cells_.row && col==cells_.column && GetFocus()==window_) DrawFocusRect(dc,&r);
        auto value=model.cell(row,col);
        if (cell.kind==CellKind::check) value=value==L"1" ? L"\u2611" : L"\u2610";
        SetTextColor(dc,ink);
        InflateRect(&r,-std::max(2L,std::lround(4*columnScale_)),0);
        DrawTextW(dc,value.c_str(),-1,&r,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    }
    RestoreDC(dc,saved);
}

bool Collection::treeInput(UINT msg,WPARAM wp,LPARAM lp) {
    auto& state=interaction_;
    if (msg==WM_KEYDOWN && wp==VK_F2) return beginRename(selectedTreeId());
    if (msg==WM_KEYDOWN && (wp==VK_UP || wp==VK_DOWN) && GetKeyState(VK_SHIFT)<0 && state.options->multiple) {
        auto item=TreeView_GetSelection(window_);
        if (!item) return false;
        auto next=wp==VK_UP ? TreeView_GetPrevVisible(window_,item) : TreeView_GetNextVisible(window_,item);
        if (next && state.choose(rowToken(indexOf(next)),false,true,visibleIds())) syncPrimary(true);
        return true;
    }
    if (msg==WM_LBUTTONDOWN) {
        const int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
        const Id key=rowToken(hit({x,y}));
        if (!key) return false; // Native expansion buttons and empty space.
        SetFocus(window_);
        clickTarget_=key;
        const bool range=(wp&MK_SHIFT)!=0;
        const bool update=state.press(key,x,y,(wp&MK_CONTROL)!=0,range,range?visibleIds():std::vector<Id>{});
        SetCapture(window_);
        if (update) syncPrimary(true);
        return true;
    }
    if (!state.pressed) return false;
    if (msg==WM_CANCELMODE || (msg==WM_CAPTURECHANGED && !releasing_) || msg==WM_KILLFOCUS ||
        (msg==WM_KEYDOWN && wp==VK_ESCAPE)) {
        cancelPress();
        return msg==WM_KEYDOWN;
    }
    if (msg!=WM_MOUSEMOVE && msg!=WM_LBUTTONUP) return false;
    const int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
    const Id key=rowToken(hit({x,y}));
    if (msg==WM_MOUSEMOVE) {
        const Id old=state.target;
        state.move(key,x,y,GetSystemMetricsForDpi(SM_CXDRAG,GetDpiForWindow(window_)));
        if (old!=state.target) {
            int row=tree_.index(state.target);
            TreeView_SelectDropTarget(window_,row<0 ? nullptr : tree_.handles[row]);
        }
        return true;
    }
    TreeView_SelectDropTarget(window_,nullptr);
    // End capture before validation. A callback can replace the entire snapshot.
    releasing_=true;
    if (GetCapture()==window_) ReleaseCapture();
    releasing_=false;
    if (state.release(*this,key,*tree_.nodes,tree_.byId)==detail::TreeInteraction::Release::selection) syncPrimary(true);
    return true;
}

LRESULT CALLBACK Collection::input(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data) {
    auto& c=*reinterpret_cast<Collection*>(data);
    if (msg==WM_NCDESTROY) {c.field_=c.note_=nullptr;RemoveWindowSubclass(w,input,id);}
    if (c.interaction_.options) {
        if (msg==WM_CTLCOLOREDIT && reinterpret_cast<HWND>(lp)==c.field_) {
            HDC dc=reinterpret_cast<HDC>(wp);
            const auto bg=TreeView_GetBkColor(w);
            SetTextColor(dc,TreeView_GetTextColor(w));
            SetBkColor(dc,bg);
            SetDCBrushColor(dc,bg);
            return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
        }
        if (msg==WM_GETDLGCODE && lp && wp==VK_ESCAPE && c.interaction_.pressed) return DLGC_WANTMESSAGE;
        if (c.treeInput(msg,wp,lp)) return 0;
    }
    if (c.widget_->table && c.widget_->table->transfer && c.tableInput(msg,wp,lp)) return 0;
    if (msg==WM_KEYDOWN && wp==VK_F2 && c.widget_->table && c.widget_->table->cells) {
        for (int col=0;col<int(c.widget_->table->columns.size());++col)
            if (c.openCell(c.selected(),col)) return 0;
    }
    if (c.field_ && (msg==WM_SIZE || msg==WM_MOUSEWHEEL || msg==WM_VSCROLL || msg==WM_HSCROLL ||
                     msg==LVM_SCROLL || msg==LVM_SETCOLUMNWIDTH)) {
        auto result=DefSubclassProc(w,msg,wp,lp);
        c.positionCell(false);
        return result;
    }
    if (msg==WM_GETDLGCODE && lp && wp==VK_RETURN)
        return DefSubclassProc(w,msg,wp,lp)|DLGC_WANTMESSAGE;
    if (msg==WM_CHAR && wp==VK_RETURN) return 0;
    if (msg==WM_KEYDOWN && wp==VK_RETURN) {
        if (c.selected()>=0 && c.activated) c.activated();
        return 0;
    }
    if (msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK) {
        const int row=c.hit({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
        const auto token=c.rowToken(row);
        if (msg==WM_LBUTTONDOWN) c.clickTarget_=token;
        else {
            const auto first=c.clickTarget_;
            c.clickTarget_=0;
            if (!token || first!=token || row!=c.selected()) return 0;
            if (c.widget_->table && c.widget_->table->cells) {
                LVHITTESTINFO info{};
                info.pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                if (ListView_SubItemHitTest(w,&info)==row && c.openCell(row,info.iSubItem)) return 0;
            }
            // Let the native tree handle expansion of a branch on a double-click.
            if (c.widget_->type!=Type::tree || c.tree_.children[row].empty()) {
                if (c.activated) c.activated();
                return 0;
            }
        }
    }
    return DefSubclassProc(w,msg,wp,lp);
}

bool Collection::TreeItems::insert(HWND window, HTREEITEM parent, const std::vector<int>& indices) {
    // Inserting before the first avoids quadratic scans of long sibling lists.
    for (auto it = indices.rbegin(); it != indices.rend(); ++it) {
        const int i = *it;
        if (handles[i]) continue;
        TVINSERTSTRUCTW node{};
        node.hParent = parent;
        node.hInsertAfter = TVI_FIRST;
        node.item.mask = TVIF_TEXT | TVIF_PARAM | TVIF_CHILDREN;
        node.item.pszText = const_cast<wchar_t*>((*nodes)[i].text.c_str());
        node.item.lParam = i;
        node.item.cChildren = !children[i].empty();
        if (!icons.empty()) {
            node.item.mask |= TVIF_IMAGE | TVIF_SELECTEDIMAGE;
            node.item.iImage = node.item.iSelectedImage = I_IMAGECALLBACK;
        }
        handles[i] = TreeView_InsertItem(window, &node);
        if (!handles[i]) return false;
    }
    return true;
}

bool Collection::TreeItems::materializeExpanded(HWND window, std::vector<bool> branches) {
    // Expanded descendants can be remembered beneath a collapsed ancestor.
    for (size_t i = branches.size(); i-- > 0; ) {
        const int parent = (*nodes)[i].parent;
        if (branches[i] && parent >= 0) branches[parent] = true;
    }
    for (size_t i = 0; i < branches.size(); ++i)
        if (branches[i] && !insert(window,handles[i],children[i])) return false;
    return true;
}

std::optional<TreeViewport> Collection::treeViewport() const {
    if (tree_.byId.size() != tree_.nodes->size()) return {};
    TreeViewport state;
    for (size_t i = 0; i < tree_.handles.size(); ++i) {
        if (tree_.handles[i] && !tree_.children[i].empty() &&
            (TreeView_GetItemState(window_,tree_.handles[i],TVIS_EXPANDED) & TVIS_EXPANDED))
            state.expandedIds.push_back((*tree_.nodes)[i].id);
    }
    const int top = indexOf(TreeView_GetFirstVisible(window_));
    if (top >= 0) state.firstVisibleId = (*tree_.nodes)[top].id;
    state.horizontalOffset = MulDiv(GetScrollPos(window_,SB_HORZ),96,GetDpiForWindow(window_));
    return state;
}

bool Collection::setTreeViewport(const TreeViewport& state) {
    if (tree_.byId.size() != tree_.nodes->size() || state.horizontalOffset < 0) return false;
    const auto& nodes = *tree_.nodes;
    std::vector<bool> expanded(nodes.size());
    for (Id id : state.expandedIds) {
        const int i = tree_.index(id);
        if (i >= 0 && !tree_.children[i].empty()) expanded[i] = true;
    }
    const int caret = selected();
    for (int i = caret < 0 ? -1 : nodes[caret].parent; i >= 0; i = nodes[i].parent)
        expanded[i] = true;
    if (!tree_.materializeExpanded(window_,expanded)) return false;
    for (int i = count_; i-- > 0; ) {
        const auto item = tree_.handles[i];
        if (item && !tree_.children[i].empty() &&
            bool(TreeView_GetItemState(window_,item,TVIS_EXPANDED) & TVIS_EXPANDED) != expanded[i])
            TreeView_Expand(window_,item,expanded[i] ? TVE_EXPAND : TVE_COLLAPSE);
    }
    int top = tree_.index(state.firstVisibleId);
    for (int p = top < 0 ? -1 : nodes[top].parent; p >= 0; p = nodes[p].parent)
        if (!expanded[p]) top = p;
    if (top >= 0) TreeView_SelectSetFirstVisible(window_,tree_.handles[top]);
    const int x = MulDiv(std::min(state.horizontalOffset,65535),GetDpiForWindow(window_),96);
    if (GetScrollPos(window_,SB_HORZ) != x)
        SendMessageW(window_,WM_HSCROLL,MAKEWPARAM(SB_THUMBPOSITION,std::min(x,65535)),0);
    return true;
}

int Collection::indexOf(HTREEITEM handle) const {
    TVITEMW item{};
    item.mask = TVIF_PARAM;
    item.hItem = handle;
    return handle && TreeView_GetItem(window_, &item) ? static_cast<int>(item.lParam) : -1;
}

int Collection::selected() const {
    return widget_->type == Type::tree ? indexOf(TreeView_GetSelection(window_)) :
        ListView_GetNextItem(window_, -1, LVNI_SELECTED);
}

Id Collection::selectedTreeId() const {
    const int row = indexOf(TreeView_GetSelection(window_));
    return row < 0 ? 0 : (*tree_.nodes)[row].id;
}

bool Collection::selectTreeId(Id id) {
    const int row = tree_.index(id);
    if (id && row < 0) return false;
    select(row);
    return true;
}

Id Collection::selectedTableRowId() const {
    const int row = selected();
    const auto& ids = widget_->table->rowIds;
    return ids && row >= 0 ? (*ids)[row] : 0;
}

bool Collection::selectTableRowId(Id id) {
    if (!widget_->table->rowIds) return false;
    const auto it = tableIndex_.find(id);
    if (id && it == tableIndex_.end()) return false;
    select(id ? it->second : -1);
    return true;
}

bool Collection::setTableRows(TableRows rows) {
    const auto previous = widget_->table;
    if (!previous->rowIds || !rows.cell) return false;
    auto next = std::make_shared<TableModel>(TableModel::keyed(previous->columns,std::move(rows)));
    next->cells=previous->cells;
    next->transfer=previous->transfer;
    const auto& ids = *previous->rowIds;
    if (*next->rowIds == ids) {
        ++cells_.revision;
        widget_->table = std::move(next);
        InvalidateRect(window_,nullptr,FALSE);
        return true;
    }
    std::unordered_map<Id,int> index;
    if (!indexTableRows(*next,index)) return false;
    const int wasSelected = selected();
    const int selection = survivingRow(ids,wasSelected,index);
    const int focus = survivingRow(ids,ListView_GetNextItem(window_,-1,LVNI_FOCUSED),index);
    const int first = ListView_GetTopIndex(window_);
    const int anchor = survivingRow(ids,first,index);
    const int horizontal = GetScrollPos(window_,SB_HORZ);

    // The control can ask for text synchronously when its item count changes.
    widget_->table = next;
    count_ = next->rows;
    if (count_ != previous->rows && !ListView_SetItemCountEx(window_,count_,LVSICF_NOSCROLL | LVSICF_NOINVALIDATEALL)) {
        widget_->table = previous;
        count_ = previous->rows;
        return false;
    }
    tableIndex_.swap(index);
    if (next->transfer) {
        if (cells_.dragging && GetCapture()==window_) ReleaseCapture();
        cells_.point(selection,cells_.column);
    }
    ListView_SetItemState(window_,-1,0,LVIS_SELECTED | LVIS_FOCUSED);
    if (selection >= 0) ListView_SetItemState(window_,selection,LVIS_SELECTED,LVIS_SELECTED);
    if (focus >= 0) ListView_SetItemState(window_,focus,LVIS_FOCUSED,LVIS_FOCUSED);
    ListView_SetSelectionMark(window_,selection);
    // Keep an outstanding user notification, but updates themselves are silent.
    last_ = wasSelected == last_ ? selected() : -2;
    if (anchor >= 0 && ListView_GetTopIndex(window_) != anchor) {
        ListView_EnsureVisible(window_,anchor,FALSE);
        RECT rect{};
        if (ListView_GetItemRect(window_,anchor,&rect,LVIR_BOUNDS)) {
            const auto delta = static_cast<long long>(anchor - ListView_GetTopIndex(window_)) * (rect.bottom - rect.top);
            ListView_Scroll(window_,0,static_cast<int>(std::clamp<long long>(delta,INT_MIN,INT_MAX)));
        }
    }
    ListView_Scroll(window_,horizontal - GetScrollPos(window_,SB_HORZ),0);
    positionCell(true);
    InvalidateRect(window_,nullptr,FALSE);
    return true;
}

bool Collection::refreshTableRow(Id id) {
    auto it = tableIndex_.find(id);
    return it != tableIndex_.end() && ListView_RedrawItems(window_,it->second,it->second);
}

bool Collection::setTreeText(Id id, std::wstring text) {
    const int row = tree_.index(id);
    if (row < 0) return false;
    auto& old = (*tree_.nodes)[row].text;
    if (old == text) return true;
    if (auto h = tree_.handles[row]) {
        TVITEMW item{};
        item.mask = TVIF_TEXT;
        item.hItem = h;
        item.pszText = text.data();
        if (!TreeView_SetItem(window_, &item)) return false;
    }
    old.swap(text);
    return true;
}

bool Collection::renameTreeLabels(const std::vector<TreeNode>& rows) {
    const auto& old = *tree_.nodes;
    auto label = [&](size_t i, const std::wstring& text) {
        TVITEMW item{};
        item.mask = TVIF_TEXT;
        item.hItem = tree_.handles[i];
        item.pszText = const_cast<wchar_t*>(text.c_str());
        return TreeView_SetItem(window_, &item);
    };
    for (size_t i = 0; i < rows.size(); ++i) {
        if (!tree_.handles[i] || old[i].text == rows[i].text) continue;
        if (!label(i,rows[i].text)) {
            for (size_t j = 0; j < i; ++j)
                if (tree_.handles[j] && old[j].text != rows[j].text) label(j,old[j].text);
            return false;
        }
    }
    return true;
}

int Collection::scrollAnchor(HTREEITEM first, const TreeItems& next, const std::vector<bool>& visible) const {
    // Keep the same top row. If it disappeared, prefer its next visible neighbour.
    auto anchorAt = [&](HTREEITEM item) {
        const int index = indexOf(item);
        const int target = index < 0 ? -1 : next.index((*tree_.nodes)[index].id);
        return target >= 0 && visible[target] ? target : -1;
    };
    int anchor = -1;
    for (auto h = first; h && anchor < 0; h = TreeView_GetNextVisible(window_,h)) anchor = anchorAt(h);
    for (auto h = first; h && anchor < 0; h = TreeView_GetPrevVisible(window_,h)) anchor = anchorAt(h);
    return anchor;
}

bool Collection::setTreeNodes(std::vector<TreeNode> nodes) {
    if (tree_.byId.size() != tree_.nodes->size()) return false;
    auto snapshot = std::make_shared<std::vector<TreeNode>>(std::move(nodes));
    const auto& old = *tree_.nodes;
    const auto& rows = *snapshot;
    const bool sameStructure = std::equal(old.begin(),old.end(),rows.begin(),rows.end(),
        [](const TreeNode& a, const TreeNode& b) {
            return a.id == b.id && a.parent == b.parent && a.icon == b.icon && a.expandedIcon == b.expandedIcon;
        });
    if (sameStructure) {
        if (!renameTreeLabels(rows)) return false;
        tree_.nodes = std::move(snapshot);
        widget_->nodes = tree_.nodes;
        return true;
    }

    TreeItems next;
    if (!next.prepare(std::move(snapshot),true)) return false;
    const int previous = selected();
    const bool pendingSelection = previous != last_;
    int selection = -1;
    for (int i = previous; i >= 0 && selection < 0; i = old[i].parent)
        selection = next.index(old[i].id);

    if (interaction_.options) {
        Id fallback=selection<0 ? 0 : rows[selection].id;
        selection=next.index(interaction_.survivor(next.byId,fallback));
    }
    std::vector<bool> expanded(rows.size()), visible(rows.size());
    for (size_t i = 0; i < old.size(); ++i) {
        const int to = next.index(old[i].id);
        if (to >= 0 && tree_.handles[i])
            expanded[to] = (TreeView_GetItemState(window_,tree_.handles[i],TVIS_EXPANDED) & TVIS_EXPANDED) != 0;
    }
    if (selection >= 0)
        for (int i = rows[selection].parent; i >= 0; i = rows[i].parent) expanded[i] = true;
    for (size_t i = 0; i < rows.size(); ++i) {
        const int p = rows[i].parent;
        visible[i] = p < 0 || (visible[p] && expanded[p]);
    }
    const auto first = TreeView_GetFirstVisible(window_);
    const int anchor = scrollAnchor(first,next,visible);
    const int horizontal = GetScrollPos(window_,SB_HORZ);

    const bool redraw = (GetWindowLongPtrW(window_,GWL_STYLE) & WS_VISIBLE) != 0;
    if (redraw) SendMessageW(window_,WM_SETREDRAW,FALSE,0);
    bool ok = next.insert(window_,TVI_ROOT,next.roots);
    if (ok) ok = next.materializeExpanded(window_,expanded);
    if (ok) ok = sizeImages(next, imageSize_ ? imageSize_ : 16);
    if (ok) {
        if (interaction_.options) {
            cancelPress();
            interaction_.reconcile(next.byId,selection<0 ? 0 : rows[selection].id);
        }
        selecting_=true;
        // All fallible item and icon creation finished. Retire the old native roots.
        for (int root : tree_.roots) TreeView_DeleteItem(window_,tree_.handles[root]);
        tree_ = std::move(next);
        widget_->nodes = tree_.nodes;
        count_ = static_cast<int>(rows.size());
        for (int i = count_; i-- > 0; )
            if (expanded[i] && !tree_.children[i].empty()) TreeView_Expand(window_,tree_.handles[i],TVE_EXPAND);
        TreeView_SelectItem(window_,selection < 0 ? nullptr : tree_.handles[selection]);
        last_ = pendingSelection ? -2 : selected();
        selecting_=false;
    } else {
        for (int root : next.roots) if (next.handles[root]) TreeView_DeleteItem(window_,next.handles[root]);
    }
    // The common control recalculates its scroll range when redraw is enabled.
    if (redraw) SendMessageW(window_,WM_SETREDRAW,TRUE,0);
    const auto top = ok ? (anchor >= 0 ? tree_.handles[anchor] : nullptr) : first;
    if (top) TreeView_SelectSetFirstVisible(window_,top);
    if (GetScrollPos(window_,SB_HORZ) != horizontal)
        SendMessageW(window_,WM_HSCROLL,MAKEWPARAM(SB_THUMBPOSITION,horizontal),0);
    if (ok && field_) positionCell(false);
    if (redraw) RedrawWindow(window_,nullptr,nullptr,RDW_INVALIDATE | RDW_FRAME | RDW_ERASE);
    return ok;
}

void Collection::select(int index) {
    if (interaction_.options) {
        cancelPress();
        interaction_.single(rowToken(index));
        InvalidateRect(window_,nullptr,FALSE);
    }
    selectRow(index);
    if (widget_->table && widget_->table->transfer) {
        cells_.point(selected(),cells_.column);
        InvalidateRect(window_,nullptr,FALSE);
    }
}

bool Collection::revealParents(int index) {
    std::vector<int> parents;
    for (int p=(*tree_.nodes)[index].parent;p>=0;p=(*tree_.nodes)[p].parent) parents.push_back(p);
    for (auto it=parents.rbegin();it!=parents.rend();++it) {
        if (!TreeView_GetChild(window_,tree_.handles[*it]) &&
            !tree_.insert(window_,tree_.handles[*it],tree_.children[*it])) return false;
        TreeView_Expand(window_,tree_.handles[*it],TVE_EXPAND);
    }
    return tree_.handles[index]!=nullptr;
}

void Collection::selectRow(int index) {
    if (index < 0 || index >= count_) index = -1;
    selecting_ = true;
    if (widget_->type == Type::tree) {
        if (index>=0) revealParents(index);
        TreeView_SelectItem(window_, index < 0 ? nullptr : tree_.handles[index]);
    } else {
        ListView_SetItemState(window_, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
        if (index >= 0) {
            ListView_SetItemState(window_, index, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(window_, index, FALSE);
        }
    }
    last_ = selected();
    selecting_ = false;
}

LRESULT Collection::notify(NMHDR& event) {
    auto& table=widget_->table;
    if (interaction_.options && !selecting_ && event.code==TVN_SELCHANGEDW) {
        interaction_.single(selectedTreeId());
        InvalidateRect(window_,nullptr,FALSE);
    }
    if (interaction_.options && event.code==NM_CUSTOMDRAW) {
        auto& info=reinterpret_cast<NMTVCUSTOMDRAW&>(event);
        if (info.nmcd.dwDrawStage==CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if (info.nmcd.dwDrawStage==CDDS_ITEMPREPAINT &&
            interaction_.contains(rowToken(int(info.nmcd.lItemlParam)))) {
            info.clrTextBk=GetSysColor(COLOR_HIGHLIGHT);
            info.clrText=GetSysColor(COLOR_HIGHLIGHTTEXT);
            return CDRF_NEWFONT;
        }
        return CDRF_DODEFAULT;
    }
    if (table && table->transfer && event.code==NM_CUSTOMDRAW) {
        auto& draw=reinterpret_cast<NMLVCUSTOMDRAW&>(event);
        if (draw.nmcd.dwDrawStage==CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if (draw.nmcd.dwDrawStage==CDDS_ITEMPREPAINT) { drawTableRow(draw); return CDRF_SKIPDEFAULT; }
        return CDRF_DODEFAULT;
    }
    if (table && table->cells && event.code==NM_CUSTOMDRAW) {
        auto& info=reinterpret_cast<NMLVCUSTOMDRAW&>(event);
        if (info.nmcd.dwDrawStage==CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        if (info.nmcd.dwDrawStage==CDDS_ITEMPREPAINT) return CDRF_NOTIFYSUBITEMDRAW;
        if (info.nmcd.dwDrawStage==(CDDS_ITEMPREPAINT|CDDS_SUBITEM)) {
            auto cell=detail::describeCell(*table,int(info.nmcd.dwItemSpec),info.iSubItem);
            if (cell.foreground) info.clrText=native(*cell.foreground);
            if (cell.background) info.clrTextBk=native(*cell.background);
        }
        return CDRF_DODEFAULT;
    }
    if (table && table->cells && event.code==LVN_GETINFOTIPW) {
        auto& tip=reinterpret_cast<NMLVGETINFOTIPW&>(event);
        LVHITTESTINFO hit{};
        GetCursorPos(&hit.pt);ScreenToClient(window_,&hit.pt);
        if (ListView_SubItemHitTest(window_,&hit)==tip.iItem && tip.pszText && tip.cchTextMax>0)
            lstrcpynW(tip.pszText,detail::describeCell(*table,tip.iItem,hit.iSubItem).tooltip.c_str(),tip.cchTextMax);
        return 0;
    }
    if (event.code == TVN_GETDISPINFOW) {
        auto& item = reinterpret_cast<NMTVDISPINFOW&>(event).item;
        const int index = static_cast<int>(item.lParam);
        if (index < 0 || index >= count_) return 0;
        const auto& node = (*widget_->nodes)[index];
        const bool open = (TreeView_GetItemState(window_, item.hItem, TVIS_EXPANDED) & TVIS_EXPANDED) != 0;
        auto entry = tree_.iconIndices.find(open && node.expandedIcon ? node.expandedIcon.get() : node.icon.get());
        const int image = entry == tree_.iconIndices.end() ? I_IMAGENONE : entry->second;
        if (item.mask & TVIF_IMAGE) item.iImage = image;
        if (item.mask & TVIF_SELECTEDIMAGE) item.iSelectedImage = image;
    } else if (event.code == LVN_GETDISPINFOW) {
        auto& item = reinterpret_cast<NMLVDISPINFOW&>(event).item;
        if (!(item.mask & LVIF_TEXT) || !item.pszText || item.cchTextMax <= 0 ||
            item.iItem < 0 || item.iItem >= count_) return 0;
        if (table && (item.iSubItem < 0 || static_cast<size_t>(item.iSubItem) >= table->columns.size())) return 0;
        auto value = table ? table->cell(item.iItem, item.iSubItem) : widget_->options[item.iItem];
        if (table && detail::describeCell(*table,item.iItem,item.iSubItem).kind==CellKind::check)
            value=value==L"1" ? L"\u2611" : L"\u2610";
        const auto size = std::min(value.size(), static_cast<size_t>(item.cchTextMax - 1));
        std::copy_n(value.data(), size, item.pszText);
        item.pszText[size] = L'\0';
    } else if (event.code == TVN_ITEMEXPANDINGW) {
        auto& info = reinterpret_cast<NMTREEVIEWW&>(event);
        const int index = static_cast<int>(info.itemNew.lParam);
        if (info.action == TVE_EXPAND && index >= 0 && index < count_ &&
            !TreeView_GetChild(window_, info.itemNew.hItem)) tree_.insert(window_, info.itemNew.hItem, tree_.children[index]);
    } else if (event.code == LVN_ODFINDITEMW) {
        const auto& find = reinterpret_cast<NMLVFINDITEMW&>(event);
        if (!(find.lvfi.flags & (LVFI_STRING | LVFI_PARTIAL)) || !find.lvfi.psz) return -1;
        const int length = lstrlenW(find.lvfi.psz);
        int row = std::clamp(find.iStart, 0, count_);
        for (int visited = 0; visited < count_; ++visited) {
            if (row == count_) {
                if (!(find.lvfi.flags & LVFI_WRAP)) break;
                row = 0;
            }
            const auto value = widget_->table ? widget_->table->cell(row, 0) : widget_->options[row];
            if (value.size() >= static_cast<size_t>(length) &&
                CompareStringOrdinal(value.c_str(), length, find.lvfi.psz, length, TRUE) == CSTR_EQUAL) return row;
            ++row;
        }
        return -1;
    }
    return 0;
}

bool Collection::selectionChanged() {
    const int next = selected();
    if (selecting_ || next == last_) return false;
    if (widget_->table && widget_->table->transfer && next!=cells_.row) {
        cells_.point(next,cells_.column);
        InvalidateRect(window_,nullptr,FALSE);
    }
    last_ = next;
    return true;
}

void Collection::arrange(double scale) {
    if (widget_->type == Type::tree) {
        sizeImages(tree_, std::max(1L, std::lround(16 * scale)));
    } else if (widget_->type == Type::list) {
        RECT r{};
        GetClientRect(window_, &r);
        const int target = std::max(1L, r.right);
        if (ListView_GetColumnWidth(window_, 0) != target) ListView_SetColumnWidth(window_, 0, target);
    } else if (widget_->table && columnScale_ != scale) {
        for (size_t i = 0; i < widget_->table->columns.size(); ++i)
            ListView_SetColumnWidth(window_, static_cast<int>(i),
                std::max(1L, std::lround(widget_->table->columns[i].width * scale)));
        columnScale_ = scale;
    }
    if (firstLayout_ && widget_->type != Type::tree) {
        RECT r{};
        GetClientRect(window_, &r);
        if (r.bottom > 0) {
            firstLayout_ = false;
            if (last_ >= 0) ListView_EnsureVisible(window_, last_, FALSE);
        }
    }
}

void Collection::applyColors(const ControlPaint& c, bool highContrast) {
    const auto bg = highContrast ? GetSysColor(COLOR_WINDOW) : native(c.background);
    const auto fg = highContrast ? GetSysColor(COLOR_WINDOWTEXT) : native(c.text);
    if (widget_->type == Type::tree) {
        TreeView_SetBkColor(window_, bg);
        TreeView_SetTextColor(window_, fg);
    } else {
        ListView_SetBkColor(window_, bg);
        ListView_SetTextBkColor(window_, bg);
        ListView_SetTextColor(window_, fg);
    }
}
}

namespace xn::ui::detail {
void enableCollections() {
    win32::collectionFactory.store([]() -> std::unique_ptr<win32::CollectionPeer> {
        return std::make_unique<win32::Collection>();
    }, std::memory_order_relaxed);
}
}
