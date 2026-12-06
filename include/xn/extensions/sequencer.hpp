#pragma once

#include "xn/surface.hpp"
#include <map>
#include <string>

namespace xn::sequencer {
using Id = int;
struct Track { Id id; std::wstring name; };
struct Clip { Id id, track; int first, last; std::wstring title; }; // Both endpoints are included.

class Sequence {
public:
    Sequence(int firstFrame, int lastFrame);
    int firstFrame() const { return first_; }
    int lastFrame() const { return last_; }
    Id addTrack(std::wstring name);
    Id addClip(Id track, int first, int last, std::wstring title);
    bool setRange(Id clip, Id track, int first, int last);
    bool eraseClip(Id clip);
    const auto& tracks() const { return tracks_; }
    const auto& clips() const { return clips_; }
private:
    int first_, last_;
    Id next_ = 1;
    std::map<Id, Track> tracks_;
    std::map<Id, Clip> clips_;
};

class Editor {
public:
    explicit Editor(Sequence& sequence);
    dock::Surface surface();
    int currentFrame() const { return frame_; }
    Id selectedClip() const { return selected_; }
    std::function<void(Id)> onEdit;
    std::function<void(int)> onFrame;
private:
    enum class Drag { none, pan, scrub, move, left, right };
    Sequence& sequence_;
    int frame_;
    Id selected_ = 0;
    Drag drag_ = Drag::none;
    double start_, scale_ = 8, scroll_ = 0, oldStart_ = 0, oldScroll_ = 0;
    int downX_ = 0, downY_ = 0, oldFrame_ = 0;
    Clip original_{}, preview_{};
    Id trackAt(int y) const;
    int xAt(double frame) const;
    int frameAt(int x) const;
    void setFrame(int frame);
    void preview(int x, int y);
    void paint(dock::Canvas& c, int w, int h, const ui::Palette& p) const;
    bool input(const dock::SurfaceInput& e);
};
} // namespace xn::sequencer
