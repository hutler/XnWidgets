# XnWidgets

A compact C++17 desktop UI library with a declarative widget tree, native windows and optional docking. The public widget and theme descriptions live in `include/xn`. The library uses Win32, X11 and AppKit directly.

## Platform support in 0.1.0

| Platform | Available |
| --- | --- |
| Windows 10/11 | Widget catalog, settings, stand-alone splitters and docking between top-level windows. |
| Linux (X11 or XWayland) | Portable widget, theme and docking models. Native top-level window creation, event loop and close protocol. |
| macOS | Portable models. AppKit window creation, event loop and close handling on the main thread. |

## Try it on Windows

Download the Windows x64 archive from [Releases](https://github.com/hutler/XnWidgets/releases). Run one of the included programs.

| Program | Try |
| --- | --- |
| `XnGallery` | Open the collections tab, expand a folder with open and closed icons and scroll a 100,000-row virtual table. Explore keyboard shortcuts, menus and modal dialogs. |
| `XnSettings` | Adjust the scale with the slider or numeric field. Select the custom theme on the appearance tab to change its accent color. Apply saves preferences for the demos. |
| `XnSplitter` | Drag a divider independently of the docking system. |
| `XnWidgets` | Move Inspector between the two native windows. The host survives an empty tab group. |

## Build from source

Use CMake 3.20 or newer with a C++17 compiler. Install Xcode on macOS, Visual Studio with Desktop development with C++ on Windows, or `libx11-dev` and a compiler on Ubuntu.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Visual Studio places the example executables in `build/Release/`. On Linux and macOS with a single-config generator, run `./build/XnPlatformDemo` to open a native window. Linux tests require a display. For headless Linux install `xvfb` and `xauth`, then use `xvfb-run -a ctest --test-dir build --output-on-failure`.

The Windows widget API is illustrated in [settings.cpp](examples/settings.cpp) and [gallery.cpp](examples/gallery.cpp). The `xn_ui_model`, `xn_theme` and `xn_dock` CMake targets can be used individually. Applications that render forms on Windows link `xn_ui`.

## License

[MIT](LICENSE)
