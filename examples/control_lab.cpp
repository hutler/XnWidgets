#include "xn/extensions/breadcrumbs.hpp"
#include "xn/extensions/image_view.hpp"
#include "xn/extensions/pickers.hpp"
#include "xn/extensions/scrubber.hpp"
#include "xn/extensions/shortcut_edit.hpp"
#include "xn/extensions/status_bar.hpp"
#include "xn/extensions/tags.hpp"
#include "xn/extensions/toasts.hpp"
#include "xn/extensions/vector_edit.hpp"
#include "showcase/shared.hpp"
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace {
using namespace xn;
using namespace xn::dock;
constexpr int editor=demo::labForm, preview=demo::labPreview;
enum { asset=11, material, xAxis, yAxis, zAxis, linkAxes, apply, undo, redo, pages, task,
       shortcut, record, unbind, reset, message, tagInput, addTag, tags, removeTag, suggestions };

// Each band gets local surface coordinates, including when a pointer leaves the band.
struct Band : Canvas {
    Canvas& base;
    int offset;
    Band(Canvas& c,int y):base(c),offset(y){}
    void fill(int x,int y,int w,int h,ui::Color color) override {
        if (w>0 && h>0) base.fill(x,y+offset,w,h,color);
    }
    void text(int x,int y,int w,int h,std::wstring_view s,ui::Color color) override {
        if (w>0 && h>0) base.text(x,y+offset,w,h,s,color);
    }
    double pixelScale() const override { return base.pixelScale(); }
    using Canvas::overlay;
    bool overlay(int x,int y,int w,int h,const ui::IconRaster& r) override {
        return base.overlay(x,y+offset,w,h,r);
    }
    bool blit(int x,int y,int w,int h,const ui::IconRaster& r) override {
        return base.blit(x,y+offset,w,h,r);
    }
};

std::shared_ptr<const ui::Icon> swatch(int id,int size,const VectorEdit::Value& tint) {
    auto icon=std::make_shared<ui::Icon>();
    icon->width=icon->height=size;
    icon->pixels.resize(size_t(size)*size);
    const double phase=(id%12)*.52;
    for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
        double u=(2.*x+1)/size-1,v=(2.*y+1)/size-1;
        double r=std::hypot(u,v), a=std::atan2(v,u);
        double rim=.77+.10*std::cos((3+id%6)*a+phase);
        double coverage=std::clamp((rim-r)*size,0.,1.)*std::clamp((r-.21)*size,0.,1.);
        double glow=.63+.23*std::cos(a-phase)+.14*std::cos(24*r-3*a);
        auto channel=[&](int i) {
            double hue=phase+1.6*u+.75*std::sin(a)+2*r-i*2.094;
            return unsigned(std::clamp(tint[i]*(.62+.36*std::cos(hue))*glow,0.,255.));
        };
        icon->pixels[size_t(y)*size+x]=(unsigned(coverage*255)<<24)|
            (channel(0)<<16)|(channel(1)<<8)|channel(2);
    }
    return icon;
}
ui::TileItems assets() {
    ui::TileItems items;
    const wchar_t* names[]={L"Amber",L"Ocean",L"Petal",L"Coral",L"Orbit",L"Lagoon",
                            L"Sunrise",L"Silk",L"Glacier",L"Azure",L"Violet",L"Prism"};
    for (int i=0;i<12;++i) items.items.push_back({101+i,names[i],L"RGBA"});
    items.thumbnail=[cache=std::map<std::pair<int,int>,std::shared_ptr<const ui::Icon>>{}](int id,int n) mutable {
        n=std::clamp(n,32,192);
        auto& icon=cache[{id,n}];
        if (!icon) icon=swatch(id,n,{255,255,255});
        return icon;
    };
    return items;
}
ui::TileItems materials() {
    ui::TileItems items;
    for (int i=1;i<=200;++i) {
        items.items.push_back({1000+i,L"Glass "+std::to_wstring(i),L""});
        items.items.push_back({2000+i,L"\u0421\u0442\u0435\u043a\u043b\u043e "+std::to_wstring(i),L""});
    }
    return items;
}

int runLab(bool check,const demo::LabHost& host={}) {
    Workspace app(host ? L"XnWidgets  /  Галерея" : L"Control Lab");
    History history;
    int chosen=101, materialId=1001;
    PickerLabels gridLabels,comboLabels;
    gridLabels.title=L"Choose asset"; comboLabels.title=L"Choose material";
    Picker grid(Picker::Mode::assets,assets(),gridLabels);
    Picker combo(Picker::Mode::list,materials(),comboLabels);
    VectorEdit::Value rgb{255,240,225};
    VectorEdit vector({xAxis,yAxis,zAxis},linkAxes,{0,255,1},[&]{return rgb;},
        [&](const auto& value){ if (value==VectorEdit::Value{0,0,0}) return false; rgb=value; return true; });
    TagEditor labels({tagInput,addTag,tags,removeTag,suggestions},{L"UI",L"Glass"},
                     {L"UI",L"Glass",L"Glossy",L"Soft",L"Metal",L"Particle",L"Preview"});
    double opacity=100;
    Scrubber scrub(L"Opacity %",{0,100,.5},history,[&]{return opacity;},[&](double v){opacity=v;return true;});
    ImageView image;
    Toasts alerts;
    Breadcrumbs path;
    std::vector<Breadcrumbs::Part> trail{{1,L"Library"},{2,L"Materials"},{3,L"Effects"},{4,L"Procedural"},{5,L"Patterns"}};
    path.setPath(trail);
    auto reload=[&] {
        image.setImage(chosen && app.isPanelVisible(preview) ? swatch(chosen,384,rgb) : nullptr);
    };
    path.navigate=[&](int id) {
        path.setPath({trail.begin(),trail.begin()+id});
        alerts.show({trail.at(id-1).name,L"Full path",[&]{path.setPath(trail);}});
    };
    auto editHistory=[&](bool back) {
        if (!(back ? history.undo() : history.redo())) return;
        vector.load(*app.form(editor)); reload(); app.repaint();
    };
    using Clock=Toasts::Clock;
    std::optional<Clock::time_point> started;
    std::function<void()> launch;
    StatusBar bar({{1,L"Ready",118,10,-1,{},ui::darkPalette.accent},
                   {2,L"Fit",54,2,-1,[&]{image.fit();}},
                   {3,L"1:1",54,3,-1,[&]{image.actualSize();}},
                   {4,L"Alpha",74,4,-1,[&]{image.alphaOnly(!image.alphaOnly());}},
                   {5,L"Run",64,6,-1,[&]{launch();}}});
    launch=[&] {
        if (!app.isPanelVisible(preview)) app.setPanelVisible(preview,true);
        started=Clock::now();
        alerts.clear();
        alerts.show({L"Building preview",L"Cancel",[&]{
            started.reset(); bar.update(1,L"Cancelled");
            alerts.show({L"Cancelled",L"Retry",launch});
        },std::chrono::seconds(5)});
        app.repaint();
    };
    commands::Catalog commands({
        {{task,L"Run preview",{L'R'}},[&]{launch();}},
        {{undo,L"Undo",{L'Z'}},[&]{editHistory(true);},[&]{return ui::MenuState{history.canUndo(),false};}},
        {{redo,L"Redo",{L'Y'}},[&]{editHistory(false);},[&]{return ui::MenuState{history.canRedo(),false};}}
    });
    ShortcutEdit shortcuts(commands);
    ShortcutEdit::Field binding{task,shortcut,record,unbind,reset,L"Run preview"};
    auto showKey=[&] { binding.refresh(*app.form(editor),shortcuts); };
    ui::Form form;
    form.content=ui::tabs(pages,{
        {L"Asset",ui::scrollArea(ui::column({
            ui::propertyGrid({{L"Asset",grid.field(asset,chosen)},{L"Material",combo.field(material,materialId)}}),
            ui::groupBox(L"Tint   /   XYZ",ui::column({vector.widget(),ui::button(apply,L"Apply tint"),
                ui::label(L"Each channel is 0 to 255. Black is reserved.",message)})),
            ui::row({ui::button(undo,L"Undo"),ui::button(redo,L"Redo"),ui::button(task,L"Run preview")}),
            ui::label(L"Preview   /   Wheel to zoom, drag to pan"),
            ui::label(L"F fit    Home 1:1    A alpha    Shift for fine drag")
        }))},
        {L"Tags",ui::scrollArea(ui::column({ui::label(L"Paste names separated by commas or newlines."),
            labels.widget(),ui::label(L"Enter on a tag removes it. Enter on a suggestion adds it.")}))},
        {L"Shortcuts",ui::scrollArea(ui::column({binding.widget(shortcuts),
            ui::label(L"Use Ctrl or Alt with a letter or digit."),
            ui::label(L"Undo and Redo keep their existing shortcuts.")}))}
    });
    form.onChange=[&](ui::FormView& v,int id) {
        vector.changed(v,id);
        labels.changed(v,id);
        if (id==pages) { shortcuts.cancel(); showKey(); }
    };
    form.onAction=[&](ui::FormView& v,int id) {
        if (id==asset || id==material) {
            auto& field=id==asset ? grid : combo;
            auto& value=id==asset ? chosen : materialId;
            if (auto result=field.show(v,id,value)) {
                value=*result;
                v.setText(id,field.caption(value));
                if (id==asset) reload();
                else bar.update(1,value ? combo.caption(value) : L"None");
                app.repaint();
            }
        } else if (id==apply) {
            const bool ok=vector.commit(v,history);
            v.setText(message,ok ? L"Tint applied" : L"Tint rejected. Previous values restored.");
            reload(); app.repaint();
        } else if (binding.action(shortcuts,id)) {
            showKey();
        } else if (labels.action(v,id)) {
            bar.update(1,std::to_wstring(labels.values().size())+L" tags");
            app.repaint();
        } else commands.invoke(id);
    };
    auto action=form.onAction;

    enum Region { folders, picture, number, status };
    Region focus=picture;
    Surface canvas;
    canvas.paint=[&](Canvas& c,int w,int h,const ui::Palette& p) {
        Band body(c,32),bottom(c,h-30),line(c,h-66);
        image.opacity(scrub.value()/100.);
        if (chosen) image.paint(body,w,h-100,p);
        else body.text(12,6,w-24,28,L"Choose an asset to preview it",p.muted);
        scrub.paint(line,w,34,p);
        bar.paint(bottom,w,30,p);
        path.paint(c,w,h,p);
        alerts.paint(c,w,h-68,p);
        int y=focus==picture ? 31 : focus==folders ? 29 : focus==number ? h-66 : h-30;
        c.fill(0,y,w,1,p.accent);
    };
    canvas.onInput=[&](const SurfaceInput& event) {
        auto e=event;
        if (e.kind==InputKind::cancel) {
            path.input(e); scrub.input(e); image.input(e); return true;
        }
        if (path.menuOpen()) return path.input(e);
        if (!scrub.dragging() && !image.dragging()) {
            auto notice=e; notice.height-=68;
            if (alerts.input(notice)) return true;
            if (e.kind==InputKind::key && e.key==Key::tab) {
                focus=Region((int(focus)+(e.shift ? 3 : 1))%4); return true;
            }
            if (e.kind==InputKind::down || e.kind==InputKind::doubleClick)
                focus=e.y<30 ? folders : e.y>=e.height-30 ? status : e.y>=e.height-66 ? number : picture;
        }
        if (e.kind==InputKind::wheel && !scrub.dragging()) focus=picture;
        if (focus==folders) return path.input(e);
        if (focus==number) { e.y-=e.height-66; e.height=34; return scrub.input(e); }
        if (focus==status) { e.y-=e.height-30; e.height=30; return bar.input(e); }
        e.y-=32; e.height-=100;
        return image.input(e);
    };
    if (!app.addPanel({editor,L"Inspector",std::move(form)}) ||
        !app.addPanel({preview,L"Preview",std::move(canvas)}) ||
        (!host && !app.setViewMenu(L"View",{preview},L"Reset layout"))) return 1;
    std::vector<PanelId> panels{editor,preview};
    std::function<void(ui::FormView&,ui::Id,int)> navigate;
    if (check) {
        // Mount the real picker forms as extra tabs to exercise the platform peers without a modal loop.
        auto choices=combo.dialog(1001,[](int){});
        navigate=choices.onTextNavigate;
        if (!app.addPanel({3,L"Choices",std::move(choices)}) ||
            !app.addPanel({4,L"Tiles",grid.dialog(103,[](int){})})) return 1;
        panels.insert(panels.end(),{3,4});
    }
    WorkspaceEvents events;
    events.onShortcut=[&](ui::Shortcut key) {
        auto result=shortcuts.handle(key);
        if (result==ShortcutEdit::Result::ignored) return false;
        if (result!=ShortcutEdit::Result::invoked) showKey();
        return true;
    };
    bool visible=true;
    events.onOpened=[&] {
        if (host) { reload(); showKey(); return; }
        app.setCaptions({L"Control Lab",L"View",L"Reset layout",{},
            WorkspaceCaptions::DockHint{L"Drag a tab to dock   |   Esc to cancel",L"Esc to cancel"}});
        app.dockPanel(preview,editor,Placement::right);
        reload(); showKey();
    };
    int result=check ? 2 : 0;
    events.frameIntervalMs=40;
    events.onTick=[&] {
        const auto now=Clock::now();
        const bool showing=app.isPanelVisible(preview);
        bool dirty=alerts.tick(showing,now);
        if (visible!=showing) {
            visible=showing; reload(); dirty=true;
            if (!showing) { started.reset(); bar.update(1,L"Ready"); }
        }
        if (started) {
            int progress=int(std::chrono::duration_cast<std::chrono::milliseconds>(now-*started).count()/40);
            if (progress>=100) {
                started.reset(); bar.update(1,L"Ready"); alerts.clear();
                alerts.show({L"Preview complete",L"Again",launch});
            } else bar.update(1,L"Building",progress);
            dirty=true;
        }
        if (dirty) app.repaint();
        if (!check) return;
        auto* v=app.form(editor);
        auto verify=[&] {
            if (!v || !showing) return 3;
            auto* choices=app.form(3);
            auto* tiles=app.form(4);
            if (!choices || !tiles || !tiles->tiles(3) || tiles->tiles(3)->selectedId()!=103) return 12;
            choices->setText(1,L"gLASS 13");
            navigate(*choices,1,1);
            if (choices->selectedTableRowId(3)!=1130) return 13;
            choices->setText(1,L"\u0421\u0422\u0415\u041a\u041b\u041e 2");
            if (choices->selectedTableRowId(3)!=2002) return 14;
            tiles->setText(1,L"oCEan");
            if (tiles->tiles(3)->selectedId()!=102) return 15;
            auto before=rgb;
            v->setChecked(linkAxes,true); v->setText(yAxis,L"85"); action(*v,apply);
            if (rgb!=VectorEdit::Value{85,85,85}) return 4;
            action(*v,undo);
            if (rgb!=before || history.canUndo()) return 5;
            v->setText(xAxis,L"0"); action(*v,apply);
            if (rgb!=before || v->number(xAxis)!=255 || history.canUndo()) return 6;
            v->setSelectedIndex(pages,1);
            v->setText(tagInput,L"Glass, Solid; Soft"); action(*v,addTag);
            if (labels.values().size()!=4) return 7;
            v->setSelectedIndex(tags,2); action(*v,tags);
            if (labels.values().size()!=3) return 8;
            v->setSelectedIndex(pages,2); action(*v,record);
            if (!events.onShortcut({L'Z'}) || shortcuts.conflict()!=undo || started) return 9;
            if (!events.onShortcut({27}) || shortcuts.recording()) return 10;
            action(*v,record);
            if (!events.onShortcut({L'K'}) || started || !events.onShortcut({L'K'}) || !started) return 11;
            return 0;
        };
        result=verify();
        app.requestClose();
    };
    if (host) return host(app,events);
    return app.run({panels},events) ? 1 : result;
}
} // namespace
#ifdef XN_SHOWCASE
int demo::withLab(const LabHost& host) { return runLab(false,host); }
#elif defined(_WIN32)
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int) { return runLab(std::wstring_view(args)==L"--check"); }
#else
int main(int argc,char** argv) { return runLab(argc==2 && std::string_view(argv[1])=="--check"); }
#endif
