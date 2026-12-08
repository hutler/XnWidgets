#include "xn/ui.hpp"

int runExample() {
    using namespace xn::ui;
    enum : Id { name=1, folder, preview, close };
    auto nameColumn=column({label(L"Name"),textField(name,L"Crate")},4);
    auto folderColumn=column({label(L"Folder"),textField(folder,L"Assets")},4);
    nameColumn.grow=folderColumn.grow=true;
    Form form;
    form.title=L"Nested form";
    form.width=640;
    form.content=column({
        row({std::move(nameColumn),std::move(folderColumn)},12),
        row({button(preview,L"Preview"),space(),button(close,L"Close")})
    },12);
    form.onAction=[](FormView& view,Id id) {
        if (id==preview) view.setTitle(view.text(folder)+L"/"+view.text(name));
        if (id==close) view.close();
    };
    return run(std::move(form));
}
