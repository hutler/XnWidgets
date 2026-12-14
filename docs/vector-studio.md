# Vector graphics

Link only the optional targets used by the application. All use C++17 and the existing public surface interface. A form's numeric XYZ editor is still `xn_vector_edit`.

## Draw a path

Link `xn_vector` for geometry, drawing or picking. This example can be used as a surface paint callback.

```cpp
#include <xn/extensions/vector.hpp>

void badge(xn::dock::Canvas& canvas,int w,int h,const xn::ui::Palette& palette) {
    using namespace xn::vg;
    Shape badge;
    badge.path.roundedRect({8,8,96,64},12).ellipse({56,40},16,16);
    badge.rule=FillRule::evenOdd;
    badge.fill=Paint::linear({8,8},{104,72},{{0,{palette.accent}},{1,{0x4168ed}}});
    badge.stroke=Paint::solid(palette.text);
    badge.width=2;
    Options view;
    view.clip=Rect{0,0,120,96};
    paint(canvas,{badge},w,h,view);
}
```

- Store a `vg::Scene` back to front. For picking, iterate backwards and call `hitTest(shape, mouse, view, pixelScale)` with the same view. It tests geometry including stroke boundaries, independent of color and opacity. The clip excludes its right and bottom edges.
- Positions are logical units for `paint` and physical pixels for `rasterize`. The latter returns transparent straight-alpha ARGB. A custom canvas must implement `overlay`. Check the return value of `paint` or `IconRaster::valid()` before using the output.
- `view.view * shape.transform` maps object space into the destination. Stroke width and gradients are in object space. Fill implicitly closes open contours. Stroke respects open ends, cap and join styles. Miter limit is 4. Use `xn_drawing` for dashed polylines.
- Start a contour with `moveTo`. `lineTo`, `quadraticTo`, `cubicTo` and `arc` extend it. `ellipse` and `roundedRect` create closed contours. Arc angles use radians. Each arc becomes cubic segments spanning at most a quarter turn. The mutable anchors store incoming and outgoing **offsets**.
- This is a CPU renderer for UI graphics. Curves subdivide to a subpixel tolerance in the destination. Coverage uses four scanlines per pixel and fractional horizontal spans. Images are limited to 16,384 pixels per side and 16,777,216 pixels total. A shape may produce at most 500,000 edges. Singular transforms, invalid geometry or excessive subdivision can fail a frame. Cache static artwork in the host when appropriate.

Run `ctest --test-dir build -C Release -R vector_graphics --output-on-failure --no-tests=error` to exercise geometry, picking, alpha and fractional DPI without a window.
