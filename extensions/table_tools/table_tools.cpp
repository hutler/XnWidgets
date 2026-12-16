#include <xn/extensions/table_tools.hpp>
#include "table_editor.hpp"
#include "table_range.hpp"
#include <climits>
#include <unordered_set>

namespace xn::table_tools {
namespace {
constexpr size_t maxCells=1'000'000, maxUnits=16*1024*1024;
bool fits(const ui::TableModel& model,Range r) {
    return model.cell && r.top>=0 && r.left>=0 && r.top<=r.bottom && r.left<=r.right &&
           r.bottom<model.rows && model.columns.size()<=INT_MAX && r.right<int(model.columns.size());
}
bool newline(wchar_t ch) { return ch==L'\r' || ch==L'\n'; }

// A quote at the beginning of a field opens a quoted value. Interior quotes are doubled.
bool readField(std::wstring_view text,size_t& at,std::wstring& value) {
    if (at<text.size() && text[at]==L'"') {
        ++at;
        while (at<text.size()) {
            auto ch=text[at++];
            if (!ch) return false;
            if (ch!=L'"') value+=ch;
            else if (at<text.size() && text[at]==L'"') { ++at; value+=L'"'; }
            else return at==text.size() || text[at]==L'\t' || newline(text[at]);
        }
        return false;
    }
    const auto first=at;
    while (at<text.size() && !newline(text[at]) && text[at]!=L'\t')
        if (!text[at++]) return false;
    value=text.substr(first,at-first);
    return true;
}
}

std::optional<std::wstring> copy(const ui::TableModel& model,Range r) {
    if (!fits(model,r) || size_t(r.bottom-r.top+1)>maxCells/size_t(r.right-r.left+1)) return {};
    std::wstring text;
    for (int row=r.top;row<=r.bottom;++row) {
        if (row!=r.top) text+=L"\r\n";
        for (int col=r.left;col<=r.right;++col) {
            if (col!=r.left) text+=L'\t';
            const auto value=model.cell(row,col);
            if (text.size()>maxUnits || value.size()>maxUnits-text.size() || value.find(L'\0')!=value.npos) return {};
            if (value.find_first_of(L"\"\r\n\t")==value.npos && !(value.empty() && r.left==r.right)) {
                text+=value;
            } else {
                text+=L'"';
                for (auto c:value) { if (c==L'"') text+=c; text+=c; }
                text+=L'"';
            }
            if (text.size()>maxUnits) return {};
        }
    }
    return text;
}

Result paste(const ui::TableModel& model,Range r,std::wstring_view text,const Options& options) {
    auto reject=[&](int row,int col,std::wstring why) {
        return Result{r,Error{row,col,std::move(why)}};
    };
    if (!fits(model,r) || !model.rowIds || model.rowIds->size()!=size_t(model.rows) || !options.commit)
        return reject(r.top,r.left,L"Invalid destination or no transaction handler");
    if (text.size()>maxUnits) return reject(r.top,r.left,L"Clipboard text is too large");
    const bool single=r.top==r.bottom && r.left==r.right;
    std::vector<Edit> edits;
    std::unordered_set<ui::Id> seen;
    size_t at=0;
    int last=-1,row=r.top;
    for (;;) {
        if (row>=model.rows || (!single && row>r.bottom))
            return reject(row,r.left,L"Too many rows");
        const auto id=(*model.rowIds)[row];
        if (id<=0 || !seen.insert(id).second) return reject(row,r.left,L"Invalid row ID");
        int col=r.left;
        for (;;) {
            if (col>=int(model.columns.size()) || (!single && col>r.right) || (last>=0 && col>last))
                return reject(row,col,L"Too many columns");
            if (edits.size()>=maxCells) return reject(row,col,L"Too many cells");
            std::wstring value;
            if (!readField(text,at,value)) return reject(row,col,L"Malformed TSV field");
            edits.push_back({row,col,id,std::move(value)});
            if (at==text.size() || text[at]!=L'\t') break;
            ++at; ++col;
        }
        if ((last>=0 && col<last) || (!single && col<r.right))
            return reject(row,col+1,L"Missing column");
        last=col;
        if (at==text.size()) break;
        if (text[at++]==L'\r' && at<text.size() && text[at]==L'\n') ++at;
        if (at==text.size()) break; // One final line ending is a terminator.
        ++row;
    }
    if (!single && row<r.bottom) return reject(row+1,r.left,L"Missing row");
    Range block{r.top,r.left,row,last};
    for (const auto& edit:edits) {
        const auto cell=ui::detail::describeCell(model,edit.row,edit.column);
        if (cell.kind==ui::CellKind::readOnly) return reject(edit.row,edit.column,L"Read-only cell");
        auto message=ui::detail::validateCell(cell,edit.value);
        if (message.empty() && options.validate) message=options.validate(edit);
        if (!message.empty()) return reject(edit.row,edit.column,std::move(message));
    }
    return {block,options.commit(edits)};
}

void enable(ui::TableModel& model,Options options) {
    auto transfer=std::make_shared<ui::detail::TableTransfer>();
    transfer->copy=copy;
    transfer->paste=[options=std::move(options)](const ui::TableModel& m,Range r,std::wstring_view text,
                                                ui::FormView* view,ui::Id id)->std::optional<Range> {
        auto result=paste(m,r,text,options);
        if (view && options.onPaste) options.onPaste(*view,id,result);
        if (!result) return {};
        return result.range;
    };
    model.transfer=std::move(transfer);
}
}
