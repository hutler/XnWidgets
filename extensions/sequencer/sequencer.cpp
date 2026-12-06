#include "xn/extensions/sequencer.hpp"
#include <limits>
#include <stdexcept>

namespace xn::sequencer {
namespace {
constexpr int legend = 100, ruler = 30, row = 36;
constexpr int maxId = std::numeric_limits<int>::max();
}
Sequence::Sequence(int first, int last) : first_(first), last_(last) {
    if (first > last) throw std::invalid_argument("The first frame must precede or equal the last frame");
}
Id Sequence::addTrack(std::wstring name) {
    if (name.empty() || next_ == maxId) return 0;
    const Id id = next_++;
    tracks_.emplace(id, Track{id, std::move(name)});
    return id;
}
Id Sequence::addClip(Id track, int first, int last, std::wstring title) {
    if (!tracks_.count(track) || first < first_ || last > last_ || first > last || next_ == maxId) return 0;
    const Id id = next_++;
    clips_.emplace(id, Clip{id, track, first, last, std::move(title)});
    return id;
}
bool Sequence::setRange(Id id, Id track, int first, int last) {
    auto clip = clips_.find(id);
    if (clip == clips_.end() || !tracks_.count(track) || first < first_ || last > last_ || first > last) return false;
    clip->second.track = track; clip->second.first = first; clip->second.last = last;
    return true;
}
bool Sequence::eraseClip(Id id) { return clips_.erase(id) != 0; }

Editor::Editor(Sequence& sequence) : sequence_(sequence), frame_(sequence.firstFrame()), start_(frame_) {}
int Editor::xAt(double frame) const {
    const double x = legend + (frame - start_) * scale_;
    return static_cast<int>(std::lround(std::clamp(x, double(INT32_MIN/2), double(INT32_MAX/2))));
}
int Editor::frameAt(int x) const {
    const auto frame = std::floor(start_ + (double(x) - legend) / scale_);
    return static_cast<int>(std::clamp(frame, double(sequence_.firstFrame()), double(sequence_.lastFrame())));
}
Id Editor::trackAt(int y) const {
    if (y < ruler) return 0;
    auto index = static_cast<size_t>((y - ruler + scroll_) / row);
    if (index >= sequence_.tracks().size()) return 0;
    auto it = sequence_.tracks().begin();
    std::advance(it, index);
    return it->first;
}
void Editor::setFrame(int frame) {
    frame = std::clamp(frame, sequence_.firstFrame(), sequence_.lastFrame());
    if (frame == frame_) return;
    frame_ = frame;
    if (onFrame) onFrame(frame_);
}
void Editor::preview(int x, int y) {
    const auto delta = std::llround((double(x) - downX_) / scale_);
    const long long first = original_.first, last = original_.last;
    const long long minimum = sequence_.firstFrame(), maximum = sequence_.lastFrame();
    preview_ = original_;
    if (drag_ == Drag::move) {
        const auto shift = std::clamp(delta, minimum-first, maximum-last);
        preview_.first = static_cast<int>(first+shift);
        preview_.last = static_cast<int>(last+shift);
        if (auto track = trackAt(y)) preview_.track = track;
    } else if (drag_ == Drag::left) {
        preview_.first = static_cast<int>(std::clamp(first+delta, minimum, last));
    } else if (drag_ == Drag::right) {
        preview_.last = static_cast<int>(std::clamp(last+delta, first, maximum));
    }
}
void Editor::paint(dock::Canvas& c, int w, int h, const ui::Palette& p) const {
    c.fill(0,0,w,h,p.background);
    std::map<Id, int> visibleRows;
    int y = ruler - static_cast<int>(scroll_);
    for (const auto& [id, track] : sequence_.tracks()) {
        if (y >= h) break;
        if (y+row > ruler) {
            visibleRows.emplace(id, y);
            c.fill(0,y,legend,row,p.raised);
            c.text(6,y,legend-12,row,track.name,p.text);
            c.fill(0,y+row-1,w,1,p.border);
        }
        y += row;
    }
    const bool editing = drag_ == Drag::move || drag_ == Drag::left || drag_ == Drag::right;
    for (const auto& [id, stored] : sequence_.clips()) {
        const bool selected = id == selected_;
        const auto& clip = editing && selected ? preview_ : stored;
        const auto lane = visibleRows.find(clip.track);
        if (lane == visibleRows.end()) continue;
        const int left = std::max(legend,xAt(clip.first));
        const int right = std::min(w,xAt(double(clip.last)+1));
        if (right <= left) continue;
        c.fill(left,lane->second+4,right-left,row-8,selected ? p.accent : p.selection);
        c.text(left+5,lane->second+4,std::max(0,right-left-10),row-8,clip.title,selected ? p.onAccent : p.onSelection);
    }
    c.fill(0,0,w,ruler,p.surface);
    c.text(6,0,legend-12,ruler,std::to_wstring(frame_),p.text);
    int step = 1;
    while (step*scale_ < 56) step *= 2;
    for (double tick = std::ceil(start_ / step) * step; tick <= sequence_.lastFrame() && xAt(tick) < w; tick+=step) {
        const int x = xAt(tick);
        c.fill(x,ruler-6,1,6,p.border);
        c.text(x+3,0,52,ruler,std::to_wstring(static_cast<int>(tick)),p.muted);
    }
    const int cursor = xAt(frame_);
    if (cursor >= legend && cursor < w) c.fill(cursor,0,2,h,p.accent);
}
bool Editor::input(const dock::SurfaceInput& e) {
    using namespace dock;
    auto clampStart = [&](double value) { return std::clamp(value, double(sequence_.firstFrame()), double(sequence_.lastFrame())); };
    auto clampScroll = [&](double value) { return std::clamp(value, 0., std::max(0., row*double(sequence_.tracks().size()) - std::max(1,e.height-ruler))); };
    if (e.kind == InputKind::cancel || (e.kind == InputKind::key && e.key == Key::escape)) {
        if (drag_ == Drag::pan) { start_ = oldStart_; scroll_ = oldScroll_; }
        if (drag_ == Drag::scrub) setFrame(oldFrame_);
        drag_ = Drag::none; return true;
    }
    if (e.kind == InputKind::key && drag_ == Drag::none) {
        if (e.key == Key::left) { if (frame_ > sequence_.firstFrame()) setFrame(frame_-1); }
        else if (e.key == Key::right) { if (frame_ < sequence_.lastFrame()) setFrame(frame_+1); }
        else if (e.key == Key::home) { start_ = sequence_.firstFrame(); setFrame(sequence_.firstFrame()); }
        else if (e.key == Key::erase && sequence_.eraseClip(selected_)) {
            const Id removed = selected_; selected_ = 0;
            if (onEdit) onEdit(removed);
        } else return false;
        return true;
    }
    if (e.kind == InputKind::wheel && drag_ == Drag::none) {
        if (e.shift) scroll_ = clampScroll(scroll_ - e.wheel*row);
        else {
            const int x = std::max(0,e.x-legend);
            const double anchor = start_ + x/scale_;
            scale_ = std::clamp(scale_*std::pow(1.2,e.wheel), 0.5, 48.);
            start_ = clampStart(anchor - x/scale_);
        }
        return true;
    }
    if (e.kind == InputKind::move || e.kind == InputKind::up) {
        if (drag_ == Drag::none) return false;
        if (drag_ == Drag::pan) {
            start_ = clampStart(oldStart_ + (downX_-e.x)/scale_);
            scroll_ = clampScroll(oldScroll_ + downY_-e.y);
        } else if (drag_ == Drag::scrub) setFrame(frameAt(e.x));
        else {
            preview(e.x,e.y);
            if (e.kind == InputKind::up && (preview_.first != original_.first || preview_.last != original_.last ||
                preview_.track != original_.track) && sequence_.setRange(selected_,preview_.track,preview_.first,preview_.last))
                if (onEdit) onEdit(selected_);
        }
        if (e.kind == InputKind::up) drag_ = Drag::none;
        return true;
    }
    if (e.kind != InputKind::down && e.kind != InputKind::doubleClick) return false;
    downX_ = e.x; downY_ = e.y;
    if (e.button == MouseButton::middle) { oldStart_ = start_; oldScroll_ = scroll_; drag_ = Drag::pan; return true; }
    if (e.button != MouseButton::primary || e.x < legend) return false;
    if (e.y < ruler) { oldFrame_ = frame_; drag_ = Drag::scrub; setFrame(frameAt(e.x)); return true; }
    const Id track = trackAt(e.y);
    if (!track) return false;
    for (auto it = sequence_.clips().rbegin(); it != sequence_.clips().rend(); ++it) {
        const auto& clip = it->second;
        const int left = xAt(clip.first), right = xAt(double(clip.last)+1);
        if (clip.track != track || e.x < left || e.x >= right) continue;
        selected_ = clip.id;
        original_ = preview_ = clip;
        const int grip = std::min(5, (right-left)/3);
        drag_ = e.x-left < grip ? Drag::left : right-e.x <= grip ? Drag::right : Drag::move;
        return true;
    }
    selected_ = 0;
    if (e.kind == InputKind::doubleClick) {
        const int frame = frameAt(e.x);
        const int end = static_cast<int>(std::min<long long>(static_cast<long long>(frame)+9,sequence_.lastFrame()));
        selected_ = sequence_.addClip(track,frame,end,L"Clip");
        if (selected_ && onEdit) onEdit(selected_);
    }
    return true;
}
dock::Surface Editor::surface() {
    return {[this](dock::Canvas& c, int w, int h, const ui::Palette& p) { paint(c,w,h,p); }, {},
            [this](const dock::SurfaceInput& e) { return input(e); }};
}
} // namespace xn::sequencer
