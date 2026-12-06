#pragma once

#include <array>
#include <optional>
#include <vector>

namespace xn::gizmo {

struct Vec3 { double x=0, y=0, z=0; };
struct Ray { Vec3 origin, direction; }; // World space. Direction may be unnormalized.
enum class Axis { x, y, z, none };
enum class Operation { translate, rotate, scale };

struct Frame {
    Vec3 pivot;
    std::array<Vec3,3> axes{{{1,0,0},{0,1,0},{0,0,1}}}; // Orthonormal world-space directions.
    double size=1; // World distance from the pivot to the tip of a handle.
};
struct Line { Vec3 from, to; Axis axis; };

// Reuses the caller's storage. An invalid frame clears the output.
void buildLines(Operation operation, const Frame& frame, std::vector<Line>& out);
Axis hitTest(Operation operation, const Frame& frame, Ray pointer);

struct Delta {
    Operation operation;
    Axis axis;
    Vec3 pivot, direction;
    double amount; // World distance, right-handed radians, or a positive scale factor (identity = 1).
    Vec3 applyToPoint(Vec3 initialWorldPoint) const;
    Vec3 applyToVector(Vec3 initialWorldVector) const; // Linear part for transform basis vectors.
};

class Manipulator {
public:
    // Freeze the constraint at press time. A zero step disables snapping.
    // Step uses operation units, with scale snapped in increments from factor 1.
    bool begin(Operation operation, const Frame& frame, Ray pointer, double step=0);
    // Total preview relative to the starting transform. A degenerate ray leaves the last preview intact.
    std::optional<Delta> update(Ray pointer);
    // Ends capture. A click or a drag back to identity produces no edit.
    std::optional<Delta> finish();
    void cancel();
    Axis activeAxis() const { return edit_ ? edit_->axis : Axis::none; }
private:
    std::optional<Delta> edit_;
    double size_=1, step_=0, start_=0, angle_=0;
    Vec3 previousRadial_;
};
}
