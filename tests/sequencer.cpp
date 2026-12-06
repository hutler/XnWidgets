#include "xn/extensions/sequencer.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace xn;
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void check() {
    sequencer::Sequence s(0,100);
    const auto a = s.addTrack(L"A"), b = s.addTrack(L"B"), clip = s.addClip(a,5,14,L"Shot");
    require(!s.addClip(0,0,1,L"") && !s.setRange(clip,a,10,9) && !s.setRange(clip,b,95,101), "validate ranges and owners");
    sequencer::Editor editor(s);
    int commits = 0;
    editor.onEdit = [&](int) { ++commits; };
    auto panel = editor.surface();
    using I = dock::InputKind;
    auto event = [&](I kind, int x, int y) { return panel.onInput({kind,x,y,600,300,dock::MouseButton::primary}); };
    event(I::down,165,48); event(I::move,181,82);
    require(s.clips().at(clip).first == 5 && commits == 0, "preview does not mutate document");
    event(I::cancel,0,0);
    event(I::down,165,48); event(I::up,181,82);
    require(s.clips().at(clip).track == b && s.clips().at(clip).first == 7 && s.clips().at(clip).last == 16 &&
            commits == 1, "frame-snapped move across tracks");
    event(I::down,157,83); event(I::up,141,83);
    event(I::down,235,83); event(I::up,251,83);
    require(s.clips().at(clip).first == 5 && s.clips().at(clip).last == 18 && commits == 3, "trim either end");
    event(I::down,180,12); event(I::up,196,12);
    require(editor.currentFrame() == 12, "scrub timeline");
    event(I::doubleClick,420,48); event(I::up,420,48);
    require(s.clips().size() == 2, "create a new clip");
    dock::SurfaceInput e{I::key};
    e.key = dock::Key::erase; panel.onInput(e);
    require(s.clips().size() == 1, "delete selected clip");
}
}
int main() {
    try { check(); } catch (const std::exception& e) { std::cerr << e.what(); return 1; }
}
