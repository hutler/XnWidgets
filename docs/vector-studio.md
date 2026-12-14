# Vector graphics

Link only the optional targets used by the application. All use C++17 and the existing public surface interface. A form's numeric XYZ editor is still `xn_vector_edit`.

## Try Vector Studio

Build `XnVectorStudio` or open **Векторная графика** in XnShowcase. The [studio](../examples/vector_studio.cpp) displays an [editable landscape](../examples/vector_art.hpp).

1. Drag one of the white nodes on the river. Select it to reveal handles. Hold Shift to select more nodes. Press Ctrl+Z and Ctrl+Y to replay a gesture.
2. Select **Солнце** in the object tree. Undock **Инспектор**, choose a swatch, then move the panel back. For gradients the palette changes the first stop.
3. Click **Контур** to create a stroked path. Click or drag to add anchors, then click the first anchor to close the contour. Switch back to **Выбор** to adjust points. **Вписать** fits the artwork.
4. Click **SVG** to open the source panel. **Из рисунка** replaces the text with the current drawing. **Применить SVG** imports the edited text as a single undoable replacement. The source panel accepts ASCII markup.
5. Click **Сохранить как** (Ctrl+Shift+S) to save the drawing and **Открыть SVG** (Ctrl+O) to reload it. The [file dialog](file-dialogs.md) asks for confirmation before replacing an existing SVG. Opening a document can be undone. Use the arrow next to the path to switch between the last eight folders, including after a restart.

Run `XnVectorStudio --check` to exercise the mounted forms, float and redock the inspector, edit a path through the surface callback, replay history and round-trip SVG. For a smaller build set `XN_BUILD_EXAMPLES=OFF` and `BUILD_TESTING=OFF` before adding XnWidgets. Link just the targets below that you use.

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

## SVG artwork

Link `xn_svg` and include `<xn/extensions/svg.hpp>`. Use `xn::svg::parse(source, &error)` or `load(path, &error)` to get an optional `Document`. The two fields are the logical `viewBox` and editable `shapes`. `write(document)` exports normalized paths, dropping empty paths and original markup. An empty string indicates export failure. `render(document, width, height, rgb)` centers the view box and preserves its aspect ratio.

```cpp
auto doc = xn::svg::parse("<svg viewBox='0 0 16 16'><circle cx='8' cy='8' r='6' fill='currentColor'/></svg>");
if (doc) {
    xn::svg::IconCache icons(*doc);
    auto icon = icons.get(16, 1.5, 0x54cab0); // 24 physical pixels
}
```

Keep a cache per source on the UI thread. The key combines the rounded physical size and current RGB. The default capacity is eight entries, with a maximum of 64. Icons up to 1024 pixels per side are supported. Outstanding shared pointers survive eviction.

The reader accepts a static UI subset. Use a positive viewBox or unitless width and height. It reads groups, paths (M L H V C S Q T A Z and relative forms), lines, circles, ellipses, polylines, polygons and rectangles with equal corner radii. Supported transforms are matrix, translate, scale and rotate. Use presentation attributes for fill, stroke, width, joins, caps and fill rule. Supported colors are #RGB, #RRGGBB, black, white, currentColor and none. Solid colors accept fill-opacity or stroke-opacity. Declare userSpaceOnUse linear and centered radial gradients before use in defs with explicit coordinates and ordered stops.

This is a geometry converter for trusted artwork. CSS, fonts, text, images, scripts, external references, entities, filters, masks and animation are outside the subset. No resource fetches occur. Limits include 1 MiB per file, 4096 elements and 32 nested groups. The `svg` test exercises conversion, raster equivalence, cache eviction and rejection cases.

## Interactive path editing

Link `xn_path_editor`. It only requires `xn_vector`. The host supplies the document history. Keep the editor at a stable address while its surface or callbacks are live.

```cpp
#include <xn/extensions/path_editor.hpp>
#include <xn/history.hpp>

xn::paths::Editor editor;
xn::History history;
editor.setScene({xn::vg::Shape{}});
editor.setTool(xn::paths::Tool::pen);
editor.setGrid(10);
editor.onEdit = [&](size_t i, auto before, auto after) {
    history.record([&,i,before]{return editor.setShape(i,before);},
                   [&,i,after]{return editor.setShape(i,after);});
};
auto panel = editor.surface();
```

- A scene is in paint order. Use `select(index)` to change the active object silently. `onSelect` reports canvas picks. Keep shape indices stable while replaying edits or resolve them through application IDs. Repaint the workspace after programmatic changes.
- In Select mode drag a node or its handles. Shift or Ctrl toggles nodes. Drag any member to move the group. Snapping is in scene units. Delete removes selected nodes. Enter toggles the active contour. In Pen mode click to append an anchor or pull to create handles. Click the first point to close. Drawing after closure starts another contour.
- Wheel zooms around the pointer. Pan with the middle button. Escape or capture loss rolls back a preview. A completed gesture invokes `onEdit` once. Copy both shapes if keeping them. Call `cancel()` before replaying history.

The `path_editor` test exercises these operations on a headless surface.
