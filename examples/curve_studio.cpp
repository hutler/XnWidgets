#include "xn/dock.hpp"
#include "xn/extensions/curves.hpp"
#include "xn/extensions/gradient.hpp"
#include "xn/extensions/range_slider.hpp"
#include "xn/history.hpp"
#include <cstdlib>

namespace {
std::filesystem::path layoutPath() {
    std::filesystem::path directory;
#ifdef _WIN32
    wchar_t* local=nullptr;
    if (_wdupenv_s(&local,nullptr,L"LOCALAPPDATA")==0 && local) directory=local;
    std::free(local);
#elif defined(__APPLE__)
    if (const char* home=std::getenv("HOME"); home && *home)
        directory=std::filesystem::path(home)/"Library"/"Application Support";
#else
    if (const char* state=std::getenv("XDG_STATE_HOME"); state && std::filesystem::path(state).is_absolute())
        directory=state;
    else if (const char* home=std::getenv("HOME"); home && *home)
        directory=std::filesystem::path(home)/".local"/"state";
#endif
    if (directory.empty()) return {};
    return directory/"XnWidgets"/"CurveStudio"/"layout.xndock";
}
}

int runExample() {
    using namespace xn;
    curves::Editor curve;
    gradient::Editor gradient;
    range::Slider range;
    range.setValue({.15,.85});
    History history;
    dock::Workspace studio(L"Curve Studio");
    const auto path=layoutPath();
    if (!studio.setLayoutFile(path)) return 1;
    auto track=[&](auto& editor) {
        editor.onEdit=[&,model=&editor](auto before,auto after) {
            history.record([model,before]{model->setValue(before);return true;},
                           [model,after]{model->setValue(after);return true;});
            studio.repaint();
        };
    };
    track(curve); track(gradient); track(range);
    auto preview=range.surface();
    preview.paint=[&](dock::Canvas& canvas,int w,int h,const ui::Palette& p) {
        range.paint(canvas,w,h,p);
        canvas.text(16,60,w-32,24,L"Gradient sampled through the easing curve",p.text);
        const auto visible=range.displayed();
        for (int x=16;x<w-16 && h>90;++x) {
            const double time=visible.first+(visible.last-visible.first)*(x-16)/std::max(1,w-33);
            const auto color=gradient.value().sample(curve.value().valueAt(time));
            // Composite the preview over the panel background.
            ui::Color rgb=0;
            for (int shift:{16,8,0}) {
                const double back=(p.surface>>shift)&255, front=(color.rgb>>shift)&255;
                rgb|=ui::Color(std::lround(back+(front-back)*color.alpha))<<shift;
            }
            canvas.fill(x,86,1,std::min(h-90,72),rgb);
        }
    };
    if (!studio.addPanel({1,L"Bezier",curve.surface()}) || !studio.addPanel({2,L"Gradient",gradient.surface()}) ||
        !studio.addPanel({3,L"Preview range",std::move(preview)}) ||
        !studio.setCommands({{{L'Z'},[&]{if (history.undo()) studio.repaint();}},
                             {{L'Y'},[&]{if (history.redo()) studio.repaint();}}})) return 1;
    dock::WorkspaceEvents events;
    std::error_code error;
    if (path.empty() || !std::filesystem::exists(path,error))
        events.onOpened=[&]{ studio.dockPanel(2,1,dock::Placement::right); studio.dockPanel(3,1,dock::Placement::bottom); };
    return studio.run({},events);
}
#ifndef _WIN32
int main() {return runExample();}
#endif
