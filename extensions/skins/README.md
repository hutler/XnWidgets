# Authoring XnWidgets skins

A skin is a UTF-8 manifest and a set of opaque PNG atlases in one directory. Windows, Linux/X11 and macOS read the same files through the optional `xn_skins` target. Cobalt is the reference pack in `packs/cobalt/`.

| Where the artwork appears | Windows | Linux/X11 and macOS |
| --- | --- | --- |
| Standalone form and toolbar buttons | Yes | Yes |
| Dock tabs and the header strip behind them, including floating windows | Yes | Yes |
| Single-line and multiline text fields in standalone or docked forms | Yes | Yes |
| Tabs inside forms and toggle buttons | Yes | These form widgets currently require Windows. The loader validates their atlases on every platform. |

Application-owned native panels keep control of their contents and text input. Artwork yields to Windows high contrast, macOS Increase Contrast, and the X11 HighContrast or HighContrastInverse theme supplied by XSETTINGS or `GTK_THEME`. The X11 artwork renderer uses a TrueColor visual.

## Workflow for agents and artists

1. Copy the complete Cobalt folder to a new directory. Give it a new stable ASCII ID and a short display name. Change the PNG files in the new pack. The manifest declares which parts the host should draw.
2. Draw and export at native pixel size. Use a constant center color for input fields so the editable area joins its frame. Keep captions, caret indicators and icons out of the artwork. Give active tabs, focus and disabled fields distinct treatments. Check text contrast on each state.
3. Run the pack validator below. Test the pack in a real window at 100% and a higher display scale. Stretch the Inspector horizontally, float and redock it, and switch between two tabs. Check both the narrow button corners and the long header strip.
4. Type a name in an editable field, select a range and move the caret with the keyboard. Check a disabled command, a pressed button, keyboard focus and the selected tab. Switch the skin off and back on. Check Windows high contrast if available.
5. For a handoff, record the pack ID, host and scale tested, the validator result and a screenshot of the whole tool including its viewport. State which platforms and interactions were actually exercised.

## File contract

| Resource | Section in `skin.json` | Frames from top to bottom |
| --- | --- | --- |
| `buttons.png` | Root `border` and `text`, required | Normal, hover, pressed or checked, disabled |
| `tabs.png` | `tabs`, optional in format 2 | Normal, hover, selected, disabled |
| `headers.png` | `headers`, optional in format 2 | Background strip behind dock tabs. Row 0 is used. Repeat it in all four rows. |
| `fields.png` | `fields`, optional in format 2 | Normal, hover, focused or open, disabled |

Every file has four vertically stacked square tiles with no gaps or padding between tiles. For a 32-pixel tile, export a 32 × 128 PNG. Valid tile width is 8–128 pixels. Use fully opaque RGB or RGBA. Each PNG can be up to 1 MiB. The manifest can be up to 16 KiB.

Each section defines `border`, an integer starting at 1 and strictly less than half the tile width, and `text`, an array of four `#RRGGBB` colors. The painter preserves corners, stretches each edge along one axis and stretches the center in both directions. Edges scale with DPI. Keep fine details near corners. The native edit control takes its solid background from the exact center pixel of the current tile and uses the outer edge pixels for its frame. Combo boxes also use the field atlas. Workspace tabs use the normal and selected rows. Form tab strips additionally support hover and disabled states. Header text is carried by the tab.


The shipped Cobalt manifest is a complete example.

```json
{
  "format": 2,
  "id": "cobalt",
  "name": "Cobalt",
  "border": 6,
  "text": [
    "#effbff",
    "#ffffff",
    "#ffffff",
    "#d2dbe1"
  ],
  "tabs": {
    "border": 5,
    "text": [
      "#d0e0e7",
      "#f2fdff",
      "#ffffff",
      "#a0b4be"
    ]
  },
  "headers": {
    "border": 4,
    "text": [
      "#c5dae0",
      "#c5dae0",
      "#c5dae0",
      "#c5dae0"
    ]
  },
  "fields": {
    "border": 3,
    "text": [
      "#162f3c",
      "#142c39",
      "#102d37",
      "#4a626c"
    ]
  }
}
```

Use a stable ID of 1–64 lowercase ASCII letters, digits, hyphens or underscores. Display names have 1–80 UTF-16 code units. Format 1 remains valid for button-only packs. In format 2 an omitted section uses the base theme for that part. A declared section with a missing or invalid PNG invalidates the whole pack. Discovery skips invalid packs, sorts by ID, and lets a valid pack in a later search root override the same ID. Within one root the last valid directory in filename order wins.

## Try the release

Extract the archive for your platform and launch `XnSkinPreview` (on Windows, `XnSkinPreview.exe`). The demo finds the bundled Cobalt pack beside the executable. Use **Scale to 150%** to inspect the corners, **Use base theme** to compare, and **Open dock preview** to try the active tab and the strip behind it. Pass a pack directory as the first argument to preview your own artwork.

From the extracted Windows release, run `.\xn_skin_check.exe .\extensions\skins\packs\cobalt`. A successful check prints `cobalt (Cobalt) OK`.

On Linux and macOS, run `./xn_skin_check ./extensions/skins/packs/cobalt` from the extracted directory.

## Build the extension

Windows uses the Windows SDK. On Linux and macOS the optional loader uses libpng 1.6 and nlohmann/json 3.11 or later. On Ubuntu install `libpng-dev nlohmann-json3-dev`. With Homebrew use `brew install libpng nlohmann-json`. Form and workspace targets can still be built independently with `-DXN_BUILD_SKINS=OFF`.

With a single-configuration CMake generator on Linux or macOS, run the following from the source directory.

```sh
cmake -S . -B build-skins -DXN_BUILD_SKINS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-skins --target xn_skin_check XnSkinPreview
./build-skins/extensions/skins/xn_skin_check ./extensions/skins/packs/cobalt
./build-skins/XnSkinPreview ./extensions/skins/packs/cobalt
```

For the Linux GUI tests, install Xvfb, xauth, xdotool and ImageMagick, build all test targets, then run `xvfb-run -a ctest --test-dir build-skins -R skin --output-on-failure`. On macOS use `ctest --test-dir build-skins -R skin --output-on-failure` in a graphical login session.

Run the following from the XnWidgets checkout using CMake, Visual Studio C++ and the Windows SDK.

```powershell
cmake -S . -B build-skins -DXN_BUILD_EXAMPLES=OFF
cmake --build build-skins --config Release --target xn_skin_check
& ./build-skins/extensions/skins/Release/xn_skin_check.exe ./extensions/skins/packs/cobalt
```

The validator uses the application's package loader. Exit code 0 indicates a usable pack. A nonzero exit means the manifest or at least one referenced PNG needs attention. Check dimensions, opacity, state count and file names first.

## Use it in another tool

Set `XN_BUILD_SKINS=ON` before adding XnWidgets with CMake. Link your application to `xn_workspace` and `xn_skins` (or `xn_ui` and `xn_skins` for a standalone form). Include `<xn/extensions/skins.hpp>`.

```cpp
auto pack = xn::skins::load(packDirectory);
xn::ui::Theme theme;
theme.artwork = pack.artwork;
xn::dock::Workspace workspace(L"Level Tools", [&theme] { return theme; });
```

Standalone forms take the same value in `Form::theme`. Mount panels and run the workspace as usual. To enumerate installed packs, call `xn::skins::discover({bundledRoot, userRoot})`. An optional callback receives the path and reason for each rejected pack. The host chooses installation roots, saves the selected ID and controls when to refresh its theme. The immutable shared artwork remains valid after releasing the catalog. Clearing `theme.artwork` restores the base theme on the next theme refresh. System high contrast takes precedence over artwork.

## Try it in BrushRoom

Copy your directory into `%LOCALAPPDATA%\LTech27\XnWorldEditor\skins\`, restart World Editor, open BrushRoom and choose **Inspector → Skin**. **Theme** independently chooses the underlying palette. **None** restores the base controls. For an isolated editor regression test, run `ctest --test-dir <engine-build> -C Release -R "^xn_editor_skins$" --output-on-failure`. The test uses a temporary profile.
