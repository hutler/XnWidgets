#include "xn/ui.hpp"
#include <cmath>

int main() {
    using namespace xn::ui;
    Form f;
    f.title=L"Split probe";
    f.width=600; f.height=360; f.padding=0;
    f.content=splitter(1,Axis::horizontal,label(L"Left"),
        splitter(2,Axis::vertical,label(L"Top"),button(3,L"Reset"),{.5,60,60}),{.5,80,80});
    auto report=[](FormView& v) {
        v.setTitle(std::to_wstring(std::lround(1000 * *v.splitRatio(1)))+L"/"+
                   std::to_wstring(std::lround(1000 * *v.splitRatio(2))));
    };
    f.onChange=[report](FormView& v,Id){report(v);};
    f.onAction=[](FormView& v,Id){v.setSplitRatio(1,.5); v.setSplitRatio(2,.5);};
    return run(std::move(f));
}
