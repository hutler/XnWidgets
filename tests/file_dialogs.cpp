#include "xn/extensions/file_dialogs.hpp"
#include "xn/extensions/testing.hpp"
#include <chrono>
#include <fstream>
#include <cstdio>
#define CHECK(x) do { if (!(x)) {std::fprintf(stderr,"check failed at %d: %s\n",__LINE__,#x);return 1;} } while(false)
using namespace xn;
using namespace file_dialogs;
namespace fs=std::filesystem;
int main() {
    auto root=fs::temp_directory_path()/("xn-files-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(root));
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{root};
    root=fs::canonical(root);
    fs::create_directory(root/"folder");
    std::ofstream(root/"art.SVG")<<"old";
    std::ofstream(root/"other.txt")<<"other";
    Options o;
    o.directory=root;
    o.filters={{L"SVG",{L".svg"}},{L"All",{}}};
    using D=Dialog;
    D open(Mode::open,o);
    auto f=open.form();
    testing::Session a(f);
    CHECK(!a.view().setSelectedTableRowId(D::entries,3));
    CHECK(a.view().setSelectedTableRowId(D::entries,1));
    f.onAction(a.view(),D::entries);
    CHECK(!a.closed() && a.view().text(D::directory).find(L"folder")!=std::wstring::npos);
    CHECK(a.click(D::up) && a.edit(D::filename,L"other.txt") && a.click(D::accept) && !a.closed());
    CHECK(a.view().text(D::status)==o.labels.mismatch && !open.result());
    a.view().setSelectedIndex(D::filter,1);
    f.onChange(a.view(),D::filter);
    CHECK(a.view().setSelectedTableRowId(D::entries,3));
    CHECK(a.edit(D::filename,L"absent.svg") && a.click(D::accept) && !a.closed());
    CHECK(a.edit(D::filename,L"art.SVG") && a.click(D::accept) && a.closed());
    CHECK(open.result() && open.result()->path==root/"art.SVG" && !open.result()->replaceExisting);

    D save(Mode::save,o);
    testing::Session b(save.form());
    CHECK(b.edit(D::filename,L"art.SVG") && b.click(D::accept) && !b.closed());
    CHECK(b.view().text(D::status)==o.labels.exists && !save.result());
    CHECK(b.click(D::accept) && !b.closed() && b.click(D::cancel) && !save.result());
    testing::Session c(save.form());
    CHECK(c.edit(D::filename,L"art.SVG") && c.click(D::accept) && c.click(D::replace));
    CHECK(c.closed() && save.result() && save.result()->replaceExisting && save.result()->path==root/"art.SVG");
    CHECK(fs::file_size(root/"art.SVG")==3);
    testing::Session d(save.form());
    CHECK(d.edit(D::filename,L"art.SVG") && d.click(D::accept) && d.edit(D::filename,L"Река"));
    CHECK(!d.click(D::replace) && d.click(D::accept) && d.closed());
    CHECK(save.result() && save.result()->path==root/fs::u8path(u8"Река.svg") && !save.result()->replaceExisting);
    CHECK(!fs::exists(save.result()->path));

    testing::Session changed(save.form());
    CHECK(changed.edit(D::filename,L"art.SVG") && changed.click(D::accept));
    CHECK(changed.edit(D::directory,L"folder") && !changed.click(D::replace));
    CHECK(changed.click(D::go) && changed.click(D::accept));
    CHECK(save.result() && !save.result()->replaceExisting && save.result()->path==root/"folder"/"art.SVG");

    auto recent=std::make_shared<DirectoryHistory>();
    o.history=recent;
    D nav(Mode::open,o);
    testing::Session paths(nav.form());
    CHECK(paths.edit(D::directory,L"folder") && paths.click(D::go));
    CHECK(paths.edit(D::directory,L"absent") && paths.click(D::go) && paths.click(D::cancel));
    CHECK(recent->entries().size()==2 && recent->entries().front()==root/"folder");
    Options restored=o;
    restored.directory.clear();
    D again(Mode::save,restored);
    testing::Session reopened(again.form());
    CHECK(reopened.view().text(D::directory).find(L"folder")!=std::wstring::npos);
    CHECK(reopened.click(D::up) && recent->entries().front()==root && recent->entries().size()==2);
    CHECK(!recent->remember(root/"other.txt"));
    for (int i=0;i<10;++i) {
        auto path=root/"folder"/std::to_string(i);
        CHECK(fs::create_directory(path) && recent->remember(path));
    }
    CHECK(recent->entries().size()==DirectoryHistory::limit && recent->entries().front()==root/"folder"/"9");
    fs::remove(root/"folder"/"9");
    testing::Session fallback(again.form());
    CHECK(recent->entries().front()==root/"folder"/"8");
    recent->clear();
    CHECK(recent->entries().empty());
    D folder(Mode::folder,o);
    testing::Session e(folder.form());
    CHECK(!e.view().setSelectedTableRowId(D::entries,2));
    CHECK(e.edit(D::directory,L"missing") && e.click(D::go) && !e.closed());
    CHECK(e.view().text(D::status)==o.labels.unavailable);
    CHECK(e.edit(D::directory,L"folder") && e.click(D::go) && e.click(D::accept));
    CHECK(folder.result() && folder.result()->path==root/"folder");
    testing::Session g(folder.form());
    CHECK(g.view().setSelectedTableRowId(D::entries,1) && g.click(D::accept));
    CHECK(folder.result() && folder.result()->path==root/"folder");
}
