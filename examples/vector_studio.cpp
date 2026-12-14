#include "xn/dock.hpp"
#include "xn/history.hpp"
#include "vector_art.hpp"
#include "toolbar_icons.hpp"
#include <utility>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
using namespace xn;
using namespace xn::dock;
using namespace xn::ui;
using vg::Paint;
using vg::Shape;
enum { art=1, objects, inspector, source };
enum { layers=11, addPath, mode, fitView, snap, undo, redo, showSource, title, fillEnabled, fillColor,
       strokeColor, thickness, closePath, deleteNodes, summary, markup, apply, refresh, status, swatch=100 };
constexpr Color palette[]={0x6ce1bc,0x54a2ff,0xa783ff,0xff85a6,0xffb76a,0xffe6a3};
std::wstring wide(const std::string& value) { return {value.begin(),value.end()}; }
Color rgb(const Paint& p) { return p.stops.empty() ? p.color.rgb : p.stops.front().color.rgb; }
void tint(Paint& p,Color value) {
    if (p.kind==Paint::Kind::none) p=Paint::solid(value);
    auto& ink=p.stops.empty() ? p.color : p.stops.front().color;
    ink.rgb=value;
    ink.current=false;
}
std::shared_ptr<const Icon> dot(Color color) {
    static const auto circle=svg::parse("<svg viewBox='0 0 16 16'><circle cx='8' cy='8' r='7' fill='currentColor'/></svg>");
    if (!circle) return {};
    auto icon=std::make_shared<Icon>();
    static_cast<IconRaster&>(*icon)=svg::render(*circle,16,16,color);
    icon->variants.push_back(svg::render(*circle,32,32,color));
    return icon;
}

struct Studio {
    demo::VectorPreview preview;
    paths::Editor& editor=preview.editor;
    std::vector<std::wstring> names{L"Сумерки",L"Солнце",L"Звёзды",L"Горы",L"Снег",L"Долина",L"Река"};
    History history{40};
    Workspace app{L"XnVectorStudio",[]{ Theme t; t.mode=ThemeMode::dark;return t; }};
    struct State {
        svg::Document doc;
        std::vector<std::wstring> names;
        size_t active;
    };
    State state() const { return {{preview.box,editor.scene()},names,editor.active()}; }
    FormView& view(int panel) { return *app.form(panel); }
    std::vector<TreeNode> tree() const {
        std::vector<TreeNode> rows;
        for (size_t i=names.size();i-->0;) {
            auto& shape=editor.scene()[i];
            rows.push_back({-1,names[i],dot(rgb(shape.fill.kind==Paint::Kind::none ? shape.stroke : shape.fill)),{},int(i+1)});
        }
        return rows;
    }
    void sync(bool rebuild=false) {
        auto i=editor.active();
        auto& s=editor.scene()[i];
        auto& list=view(objects);
        if (rebuild) list.setTreeNodes(layers,tree());
        list.setSelectedTreeId(layers,int(i+1));
        list.setEnabled(undo,history.canUndo());
        list.setEnabled(redo,history.canRedo());
        auto& panel=view(inspector);
        size_t count=0;
        for (auto& c:s.path.contours) count+=c.nodes.size();
        panel.setText(title,names[i]+L"    ·    "+std::to_wstring(count)+L" узл.");
        panel.setChecked(fillEnabled,s.fill.kind!=Paint::Kind::none);
        panel.setColorValue(fillColor,rgb(s.fill));
        panel.setColorValue(strokeColor,rgb(s.stroke));
        panel.setSliderValue(thickness,s.stroke.kind==Paint::Kind::none ? 0 : int(std::clamp(s.width,0.,20.)));
        panel.setText(summary,s.fill.stops.empty() ? L"Цвет заливки" : L"Первый цвет градиента");
        app.repaint();
    }
    void record(size_t index,Shape before,Shape after,int group=0) {
        auto put=[this,index](Shape shape) {
            return [this,index,shape=std::move(shape)] {
                return editor.setShape(index,shape) && editor.select(index);
            };
        };
        history.record(put(std::move(before)),put(std::move(after)),group);
        sync(group!=0);
    }
    bool restore(const State& data) {
        preview.box=data.doc.viewBox;
        editor.setScene(data.doc.shapes,data.active);
        names=data.names;
        preview.fit=true;
        return true;
    }
    void replace(State next) {
        editor.cancel();
        auto previous=state();
        restore(next);
        history.record([this,previous=std::move(previous)]{return restore(previous);},
                       [this,next=std::move(next)]{return restore(next);});
        sync(true);
    }
    bool replay(bool backwards) {
        editor.cancel();
        bool result=backwards ? history.undo() : history.redo();
        sync(true);
        return result;
    }
    void exportText() {
        editor.cancel();
        auto text=svg::write({preview.box,editor.scene()});
        auto& panel=view(source);
        if (text.empty() || text.size()>1048576) {
            panel.setText(status,L"Не удалось экспортировать рисунок");
            return;
        }
        panel.setTextSilently(markup,wide(text));
        panel.setText(status,L"SVG готов. Скопируйте или измените код.");
    }
    bool applyText() {
        auto& panel=view(source);
        const auto text=panel.text(markup);
        std::string error;
        if (std::any_of(text.begin(),text.end(),[](wchar_t c){return c>127;})) {
            panel.setText(status,L"В этом примере используйте ASCII для SVG");
            return false;
        }
        std::string bytes;
        bytes.reserve(text.size());
        for (auto c:text) bytes.push_back(char(c));
        auto doc=svg::parse(bytes,&error);
        if (!doc || doc->shapes.empty() || !svg::render(*doc,128,128).valid()) {
            panel.setText(status,error.empty() ? L"Нет доступных контуров" : wide(error));
            return false;
        }
        std::vector<std::wstring> labels;
        for (size_t i=0;i<doc->shapes.size();++i) labels.push_back(L"Объект "+std::to_wstring(i+1));
        replace({std::move(*doc),std::move(labels),0});
        panel.setText(status,L"Рисунок обновлён");
        return true;
    }
    void action(Id id) {
        switch (id) {
        case addPath: {
            editor.cancel();
            auto next=state();
            next.active=next.doc.shapes.size();
            Shape s;
            s.fill={};
            s.stroke=Paint::solid(palette[0]);
            s.width=4;
            next.doc.shapes.push_back(std::move(s));
            next.names.push_back(L"Контур "+std::to_wstring(next.active+1));
            replace(std::move(next));
            editor.setTool(paths::Tool::pen);
            view(objects).setSelectedIndex(mode,1);
            break;
        }
        case fitView: preview.fit=true; break;
        case undo: replay(true); break;
        case redo: replay(false); break;
        case closePath: editor.toggleClosed(); break;
        case deleteNodes: editor.eraseSelected(); break;
        case showSource:
            app.setPanelVisible(source,true);
            if (view(source).text(markup).empty()) exportText();
            break;
        case refresh: exportText(); break;
        case apply: applyText(); break;
        default: if (id>=swatch && id<swatch+int(std::size(palette))) style(id);
        }
        app.repaint();
    }
    void style(Id id) {
        editor.cancel();
        auto& panel=view(inspector);
        auto i=editor.active();
        Shape before=editor.scene()[i], next=before;
        switch (id) {
        case fillEnabled: next.fill=panel.checked(id) ? Paint::solid(palette[0]) : Paint{}; break;
        case fillColor: tint(next.fill,panel.colorValue(id).value_or(0)); break;
        case strokeColor:
            tint(next.stroke,panel.colorValue(id).value_or(0));
            if (next.width<=0) next.width=1;
            break;
        case thickness:
            next.width=panel.sliderValue(id).value_or(0);
            if (next.stroke.kind==Paint::Kind::none) next.stroke=Paint::solid(palette[0]);
            break;
        default:
            if (id<swatch || id>=swatch+int(std::size(palette))) return;
            tint(next.fill,palette[id-swatch]);
        }
        editor.setShape(i,next);
        record(i,std::move(before),std::move(next),id);
    }
    Form browser() {
        Form f;
        f.padding=10;
        auto list=treeView(layers,tree(),0);
        list.grow=true;
        f.content=column({
            row({comboBox(mode,{L"Выбор",L"Перо"}),iconButton(addPath,L"Контур",demo::toolIcon(demo::ToolIcon::add)),
                 button(fitView,L"Вписать")}),
            row({button(undo,L"Отменить"),button(redo,L"Повторить"),button(showSource,L"SVG")}),
            std::move(list),checkBox(snap,L"Привязка к сетке",false)});
        f.onAction=[this](FormView&,Id id){action(id);};
        f.onChange=[this](FormView& v,Id id) {
            history.endGroup();
            if (id==layers) {
                auto selected=v.selectedTreeId(id);
                if (selected>0 && editor.select(size_t(selected-1))) sync();
            } else if (id==mode) editor.setTool(v.selectedIndex(id)==1 ? paths::Tool::pen : paths::Tool::select);
            else if (id==snap) editor.setGrid(10,v.checked(id));
            app.repaint();
        };
        return f;
    }
    Form properties() {
        Form f;
        f.padding=10;
        std::vector<Command> colors;
        for (int i=0;i<int(std::size(palette));++i) {
            auto text=formatColor(palette[i]);
            colors.push_back({swatch+i,text,{},text,dot(palette[i])});
        }
        auto fields=scrollArea(column({
            label(L"",title),row({button(closePath,L"Замкнуть / открыть"),button(deleteNodes,L"Удалить узлы")}),
            checkBox(fillEnabled,L"Заливка",true),label(L"",summary),
            toolbar(std::move(colors),ToolbarDisplay::iconsOnly),
            colorPicker(fillColor,L"Заливка",0),label(L"Толщина обводки"),slider(thickness,0,20,0),
            colorPicker(strokeColor,L"Обводка",0)}));
        fields.grow=true;
        f.content=column({std::move(fields)});
        f.onAction=[this](FormView&,Id id){action(id);};
        f.onChange=[this](FormView&,Id id){style(id);};
        return f;
    }
    Form code() {
        Form f;
        f.padding=10;
        auto field=multilineField(markup,L"",1048576);
        field.grow=true;
        f.content=column({row({button(refresh,L"Из рисунка"),button(apply,L"Применить SVG")}),
                          std::move(field),label(L"Нажмите «Из рисунка»",status)});
        f.onAction=[this](FormView&,Id id){action(id);};
        return f;
    }
    int checkStudio(const Surface& canvas) {
        if (view(objects).selectedTreeId(layers)!=7 || !app.floatPanel(inspector) ||
            !app.isPanelFloating(inspector)) return 4;
        const auto initial=editor.scene()[6].fill.stops.front().color.rgb;
        action(swatch);
        if (view(inspector).colorValue(fillColor)!=palette[0] || !replay(true) ||
            view(inspector).colorValue(fillColor)!=initial || !replay(false)) return 5;
        if (!app.dockPanel(inspector,objects,Placement::bottom) || app.isPanelFloating(inspector)) return 6;
        action(addPath);
        editor.setView(1,{});
        for (int i=0;i<3;++i) {
            if (!canvas.onInput({InputKind::down,40+i*40,40,360,240,MouseButton::primary}) ||
                !canvas.onInput({InputKind::up,40+i*40,60,360,240,MouseButton::primary})) return 7;
        }
        if (editor.active()!=7 || !editor.toggleClosed() || !replay(true) ||
            editor.scene()[7].path.contours[0].closed || !replay(false)) return 8;
        action(showSource);
        auto text=view(source).text(markup);
        if (text.empty() || !applyText() || editor.scene().size()!=8 || !editor.scene()[7].path.contours[0].closed) return 9;
        view(source).setTextSilently(markup,L"<svg>");
        if (applyText() || editor.scene().size()!=8 || !replay(true) || names[6]!=L"Река") return 10;
        return 0;
    }
    int run(bool check) {
        editor.onSelect=[this](size_t){history.endGroup();sync();};
        editor.onEdit=[this](size_t i,auto& a,auto& b){record(i,a,b);};
        auto canvas=preview.surface();
        if (!app.addPanel({art,L"Холст",canvas}) || !app.addPanel({objects,L"Объекты",browser()}) ||
            !app.addPanel({inspector,L"Инспектор",properties()}) || !app.addPanel({source,L"SVG",code()}) ||
            !app.setViewMenu(L"Вид",{objects,inspector,source},L"Сбросить раскладку") ||
            !app.setCommands({{{L'Z'},[this]{replay(true);}},{{L'Y'},[this]{replay(false);}}})) return 1;
        WorkspaceEvents events;
        int result=check ? 2 : 0;
        events.onOpened=[&] {
            if (!app.dockPanel(objects,art,Placement::right) || !app.dockPanel(inspector,objects,Placement::bottom) ||
                !app.dockPanel(source,objects,Placement::tabs) || !app.setPanelVisible(source,false)) {
                result=3;
                app.requestClose();
                return;
            }
            preview.fit=true;
            sync();
            app.setCaptions({L"XnVectorStudio",L"Вид",L"Сбросить раскладку",{},
                WorkspaceCaptions::DockHint{L"Колесо   Масштаб     ·     Средняя кнопка   Сдвиг     ·     Shift   Выбор узлов     ·     Ctrl+Z   Отменить",L"Колесо   Масштаб"}});
        };
        if (check) events.onTick=[&] {
            result=checkStudio(canvas);
            app.requestClose();
        };
        return app.run({{art,objects,inspector,source}},events) ? 1 : result;
    }
};
}
#ifdef _WIN32
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int) {
    return Studio{}.run(std::wstring_view(args)==L"--check");
}
#else
int main(int argc,char** argv) {
    return Studio{}.run(argc==2 && std::string_view(argv[1])=="--check");
}
#endif
