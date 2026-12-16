#pragma once
#include "xn/menu.hpp"

#include "xn/icon.hpp"
#include "xn/files.hpp"
#include "xn/split.hpp"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xn::ui {

using Id = int; // Positive, unique within a form. Zero denotes an anonymous label or container.
enum class ButtonRole { normal, accept, cancel };
enum class CheckState { unchecked, checked, mixed };
enum class ToolbarDisplay { iconsAndText, iconsOnly };

struct NumberRange {
    double minimum, maximum, step = 1;
};

enum class Align { stretch, start, center, end };
struct BoxLayout {
    int padding = 0, minWidth = 0, minHeight = 0;
    int maxWidth = 0, maxHeight = 0; // Zero means unlimited. Dimensions include padding.
    Align horizontal = Align::stretch, vertical = Align::stretch;
};
struct Shortcut {
    wchar_t key = 0; // Latin A-Z or 0-9.
    bool ctrl = true, alt = false, shift = false;
};
struct Command {
    Id id;
    std::wstring caption;
    Shortcut shortcut{};
    std::wstring tooltip;
    std::shared_ptr<const Icon> icon;
};
struct Menu { std::wstring title; std::vector<Command> commands; };
struct TableColumn { std::wstring title; int width = 120; }; // Logical units.
enum class CellKind { readOnly,text,number,check,choice };
struct TableCell {
    CellKind kind=CellKind::readOnly;
    std::vector<std::wstring> options;
    std::wstring tooltip;
    std::optional<Color> foreground,background;
};
struct TableCells {
    std::function<TableCell(Id,int)> describe;
    // Empty result accepts the draft. Otherwise the editor displays the reason and remains open.
    std::function<std::wstring(Id,int,const std::wstring&)> commit;
};
struct TableRows {
    std::vector<Id> ids; // Display order, with a unique positive ID for each row.
    std::function<std::wstring(Id rowId, int column)> cell;
};
// Inclusive, zero-based display coordinates. The default is empty.
struct TableRange {
    int top=0, left=0, bottom=-1, right=-1;
    bool contains(int row,int column) const {
        return top<=row && row<=bottom && left<=column && column<=right;
    }
};
namespace detail { struct TableTransfer; }
struct TableModel {
    std::vector<TableColumn> columns;
    int rows = 0;
    std::function<std::wstring(int row, int column)> cell;
    std::shared_ptr<const std::vector<Id>> rowIds; // Present for a keyed model, including an empty one.
    std::shared_ptr<const TableCells> cells;
    std::shared_ptr<const detail::TableTransfer> transfer; // Optional xn_table_tools binding.
    static TableModel keyed(std::vector<TableColumn> columns, TableRows rows);
};
struct TileItem {
    Id id; // Unique, positive asset ID.
    std::wstring name, caption;
};
struct TileItems {
    std::vector<TileItem> items;
    // UI thread, during painting of visible tiles. Return a cached icon or nullptr for a placeholder.
    std::function<std::shared_ptr<const Icon>(Id, int requestedPixels)> thumbnail;
};
struct TilePointer {
    int x = 0, y = 0; // Relative to the tile viewport.
    int screenX = 0, screenY = 0; // Native desktop coordinates (AppKit screen points on macOS).
};
struct TileEvent {
    std::vector<Id> ids; // Owned snapshot in display order at the start of the gesture.
    Id source = 0, target = 0; // Pressed asset and asset under the pointer. Zero denotes empty space.
    TilePointer pointer;
};
enum class TileDragPhase { begin, drop, cancel };
struct TileOptions {
    bool multiple = false; // Enables modifier clicks and drag-to-select from the grid background.
    std::function<void(TileDragPhase, const TileEvent&)> onDrag;
    std::function<void(const TileEvent&)> onContext;
    // Plain double-click on the name. Call beginRename for this ID to edit it.
    // Without a handler, the name activates the asset like the rest of the tile.
    std::function<void(Id)> onRenameRequest;
};
struct TileRename {
    // Apply the transaction in commit. Returning false leaves the draft and caret in place.
    std::function<bool(Id, const std::wstring&)> commit;
    std::function<void(Id)> cancel;
};
class TileView {
public:
    virtual ~TileView() = default;
    // Programmatic operations are silent. Invalid snapshots leave the collection intact.
    virtual bool setItems(TileItems items) = 0;
    virtual Id selectedId() const = 0; // Primary selected asset, or zero.
    virtual std::vector<Id> selectedIds() const { // In current display order.
        const Id id=selectedId();
        return id ? std::vector<Id>{id} : std::vector<Id>{};
    }
    virtual Id anchorId() const { return selectedId(); } // Fixed end of the Shift range.
    virtual bool select(Id id) = 0;
    virtual bool beginRename(Id, const std::wstring&, TileRename) { return false; }
    virtual void setTileWidth(int logicalPixels) = 0;
    virtual void refresh() = 0; // Requery visible thumbnails, e.g. after an asynchronous load.
};

struct TreeNode {
    int parent; // -1 for a root, otherwise the index of an earlier node.
    std::wstring text;
    std::shared_ptr<const Icon> icon;
    std::shared_ptr<const Icon> expandedIcon; // Defaults to icon. Resources may be shared across nodes.
    Id id = 0; // For an updatable tree, give every node a unique positive ID. Parent is still a row index.
};

class TreeView;
// Optional gestures for a fully keyed tree. The application owns the document.
struct TreeOptions {
    bool multiple = false;
    std::function<bool(Id)> canRename;
    // Commit the name and return an empty string on success. An error keeps the editor open.
    std::function<std::wstring(Id,const std::wstring&)> rename;
    // Pure validation, then one transaction for the entire selection in snapshot order.
    // Rejecting a drop does not change the tree. Publish the accepted snapshot with TreeView::setNodes.
    std::function<bool(const std::vector<Id>&,Id)> allowDrop;
    std::function<void(TreeView&,const std::vector<Id>&,Id)> onDrop;
};
class TreeView {
public:
    virtual ~TreeView() = default;
    // Same silent snapshot update as FormView::setTreeNodes, usable inside onDrop.
    virtual bool setNodes(std::vector<TreeNode> nodes) = 0;
    virtual std::vector<Id> selectedIds() const = 0;
    // Silent. The last input ID becomes the current item and the range anchor.
    virtual bool selectIds(const std::vector<Id>& ids) = 0;
    virtual bool beginRename(Id id) = 0;
};

struct TreeViewport {
    std::vector<Id> expandedIds;
    Id firstVisibleId = 0;
    int horizontalOffset = 0; // Logical pixels at 96 DPI.
};

struct Widget {
    Type type;
    Id id = 0;
    std::wstring text;
    std::vector<Widget> children;
    int gap = 0;      // Logical pixels between children of a row or column.
    bool grow = false; // Share extra space along the parent's main axis.
    bool checked = false;
    bool enabled = true;
    int maxLength = 256;
    ButtonRole role = ButtonRole::normal;
    bool startsGroup = false;
    std::shared_ptr<const ControlStyle> style;
    Axis splitAxis = Axis::horizontal;
    SplitOptions split;
    int minViewportHeight = 72; // Logical pixels. Shorter content needs only its natural height.
    std::vector<std::wstring> options;
    int selectedIndex = -1;
    int sliderMin = 0, sliderMax = 100, sliderPosition = 0;
    std::optional<NumberRange> numberRange;
    Color color = 0;
    int columns = 1;
    BoxLayout box;
    std::shared_ptr<const Icon> icon;
    std::shared_ptr<const TableModel> table;
    std::shared_ptr<const std::vector<TreeNode>> nodes;
    std::wstring tooltip;
    std::vector<Command> contextMenu;
    Shortcut shortcut;
    bool iconOnly = false;
    std::shared_ptr<const TileItems> tileItems;
    int tileWidth = 128;
    std::shared_ptr<const TileOptions> tileOptions;
    // Native tree and table context requests, including keyboard invocation.
    std::function<void(MenuPoint)> onContext;
    bool mixed = false; // Check boxes only. User input resolves mixed to checked.
    bool clearOnEscape = false; // Clear a nonempty single-line text field before dialog cancellation.
    std::vector<std::shared_ptr<const Icon>> tabIcons;
    std::shared_ptr<const TreeOptions> treeOptions;
    bool showsIconOnly() const { return iconOnly && icon && icon->rasterFor(1); }
};

Widget row(std::vector<Widget> children, int gap = 8);
Widget column(std::vector<Widget> children, int gap = 8);
Widget grid(int columns, std::vector<Widget> children, int gap = 8);
struct PropertyRow { std::wstring name; Widget editor; };
// A two-column property list. The label column uses logical pixels; editors share the
// remaining width and retain their IDs and callbacks. Use section() to group lists.
Widget propertyGrid(std::vector<PropertyRow> rows, int labelWidth = 120, int gap = 6);
Widget flow(std::vector<Widget> children, int gap = 8);
Widget frame(Widget content, BoxLayout layout);
// checked()/setChecked() read and change the expanded state. A user toggle fires onChange.
Widget section(Id id, std::wstring title, Widget content, bool expanded = true);
// A titled frame around one subtree. A named group supports setText, setStyle and setEnabled.
Widget groupBox(std::wstring title, Widget content, Id id = 0);
// Two child subtrees share space along axis. Pass zero for an anonymous divider.
// Named splitters notify Form::onChange during dragging, including rollback on Escape.
Widget splitter(Id id, Axis axis, Widget firstPane, Widget secondPane, SplitOptions options = {});
// Vertical viewport. The child keeps its natural height and fills the available width.
Widget scrollArea(Widget content, int minViewportHeight = 72, Id id = 0);
struct TabPage {
    std::wstring title;
    Widget content;
    std::shared_ptr<const Icon> icon;
};
// Pages keep their controls while hidden. Invalid initial selection opens the first page.
// An empty group has no selection. A zero id makes the group anonymous.
Widget tabs(Id id, std::vector<TabPage> pages, int selectedIndex = 0);
Widget label(std::wstring text, Id id = 0);
Widget textField(Id id, std::wstring value, int maxLength = 256);
Widget multilineField(Id id, std::wstring value, int maxLength = 65535);
Widget numberField(Id id, double value);
// Adds −/+ buttons and Up/Down stepping. Bounds must be finite and ordered, and step positive and finite.
// Stepping clamps at the endpoints. Direct text entry remains available for editing and validation.
Widget numberField(Id id, double value, NumberRange range);
// Horizontal integer slider. Both endpoints are included. A reversed range collapses to minimum.
Widget slider(Id id, int minimum, int maximum, int value);
Widget colorPicker(Id id, std::wstring caption, Color initial);
std::wstring formatColor(Color color); // #RRGGBB
// Single choice, in the supplied order. An out-of-range index leaves the selection empty.
Widget comboBox(Id id, std::vector<std::wstring> options, int selectedIndex = 0);
Widget checkBox(Id id, std::wstring caption, bool checked);
Widget checkBox(Id id, std::wstring caption, CheckState state);
// A two-state push button. User activation changes checked() and fires Form::onChange.
Widget toggleButton(Id id, std::wstring caption, bool checked = false);
Widget radioButton(Id id, std::wstring caption, bool checked, bool startsGroup = false);
Widget button(Id id, std::wstring caption, ButtonRole role = ButtonRole::normal);
Widget iconButton(Id id, std::wstring caption, std::shared_ptr<const Icon> icon);
Widget toolbar(std::vector<Command> commands, int gap = 4);
// Compact buttons keep their command name and show it when no valid icon is supplied.
Widget toolbar(std::vector<Command> commands, ToolbarDisplay display, int gap = 4);
// Selection uses the row/node index. -1 clears it. Tables request cells as needed.
// Enter activates the selected item via onAction(widget ID). Double-click activates
// a list/table row or tree leaf. Double-clicking a tree branch toggles expansion.
Widget listBox(Id id, std::vector<std::wstring> values, int selected = -1);
Widget treeView(Id id, std::vector<TreeNode> nodes, int selected = -1);
Widget treeView(Id id, std::vector<TreeNode> nodes, int selected, TreeOptions options);
Widget tableView(Id id, TableModel model, int selected = -1);
// User selection fires onChange; double-click and Enter fire onAction with the widget ID.
Widget tileView(Id id, TileItems items, int tileWidth = 128);
Widget tileView(Id id, TileItems items, int tileWidth, TileOptions options);
Widget progressBar(Id id, int percent = 0);
Widget space();

// Accepts signed decimal input with a comma or a point. Incomplete input has no value.
std::optional<double> parseNumber(std::wstring_view input);
std::wstring formatNumber(double value);

struct Form;
class FormView {
public:
    virtual ~FormView() = default;
    virtual std::wstring text(Id id) const = 0;
    virtual bool checked(Id id) const = 0;
    // Zero-based selection for a combo box or tabs, or -1. Programmatic changes do not fire onChange.
    // Tabs ignore out-of-range changes.
    virtual int selectedIndex(Id) const { return -1; }
    virtual void setSelectedIndex(Id, int) {}
    // Replace a keyed tree snapshot silently. The selected ID, expanded branches and scroll anchor
    // survive. Removing the selection selects its nearest surviving ancestor, or clears it.
    // An empty snapshot is valid. Invalid keys or parent indices leave the old tree intact.
    virtual bool setTreeNodes(Id, std::vector<TreeNode>) { return false; }
    // Update one keyed node, including a child of a collapsed branch. Selection is silent.
    virtual bool setTreeText(Id, Id, std::wstring) { return false; }
    virtual Id selectedTreeId(Id) const { return 0; } // Zero means no keyed selection.
    virtual bool setSelectedTreeId(Id, Id) { return false; } // Zero clears. Unknown IDs are rejected.
    // Keyed trees only. Restore silently, keeping the selection independent of the top row.
    // Missing IDs are ignored. Ancestors of the current selection stay expanded.
    virtual std::optional<TreeViewport> treeViewport(Id) const { return {}; }
    virtual bool setTreeViewport(Id, const TreeViewport&) { return false; }
    // Replace rows of a keyed table silently. A removed selection or top row prefers its
    // next surviving neighbour in the old order, then its predecessor. Columns stay in place.
    virtual bool setTableRows(Id, TableRows) { return false; }
    // The existing cell provider now has new values for this key. Row order is unchanged.
    virtual bool refreshTableRow(Id, Id) { return false; }
    virtual Id selectedTableRowId(Id) const { return 0; }
    virtual bool setSelectedTableRowId(Id, Id) { return false; } // Zero clears.
    std::optional<double> number(Id id) const { return parseNumber(text(id)); }
    virtual void setText(Id id, const std::wstring& value) = 0;
    // Load text into a mounted control without sending onChange. False when unsupported.
    virtual bool setTextSilently(Id, const std::wstring&) { return false; }
    virtual void setEnabled(Id id, bool enabled) = 0;
    virtual void focus(Id id) = 0;
    // Bottom-left of a visible control in desktop coordinates; empty when unavailable.
    virtual std::optional<MenuPoint> menuAnchor(Id) const { return {}; }
    // Preferred share in [0, 1], before layout clamps it to the children's minimum sizes.
    virtual std::optional<double> splitRatio(Id) const { return {}; }
    virtual void setSplitRatio(Id, double) {}
    virtual void setTitle(const std::wstring& title) = 0;
    virtual void setScale(double percent) = 0;
    virtual void setTopmost(bool enabled) = 0;
    virtual void setTheme(const Theme& theme) = 0;
    virtual void setStyle(Id id, std::shared_ptr<const ControlStyle> style) = 0;
    virtual std::optional<Color> chooseColor(Color initial) = 0;
    virtual void close() = 0;
    // Set a toggle button or check box without firing onChange.
    virtual void setChecked(Id, bool) {}
    // Mixed describes a selection with different values. checked() is false while mixed.
    virtual CheckState checkState(Id id) const {
        return checked(id) ? CheckState::checked : CheckState::unchecked;
    }
    virtual void setCheckState(Id id, CheckState value) {
        if (value != CheckState::mixed) setChecked(id,value == CheckState::checked);
    }
    // User changes (including dragging) fire onChange. The setter clamps silently to the range.
    virtual std::optional<int> sliderValue(Id) const { return {}; }
    virtual void setSliderValue(Id, int) {}
    // A confirmed change fires onChange once. Programmatic changes are silent.
    virtual std::optional<Color> colorValue(Id) const { return {}; }
    virtual void setColorValue(Id, Color) {}
    virtual int progressValue(Id) const { return -1; }
    virtual void setProgressValue(Id, int) {}
    virtual int showDialog(Form form);
    virtual void closeWithResult(int) { close(); }
    // Borrowed for the lifetime of the mounted form. Use positive widget IDs.
    virtual TileView* tiles(Id) { return nullptr; }
    // Only for the treeView overload with TreeOptions. Borrowed while mounted.
    virtual TreeView* tree(Id) { return nullptr; }
};

struct Form {
    std::wstring title;
    Widget content = column({});
    int width = 428; // Preferred client width, in logical pixels at 100%.
    int padding = 20;
    double scale = 100;
    bool topmost = false;
    std::function<void(FormView&, Id)> onAction;
    std::function<void(FormView&, Id)> onChange;
    Theme theme;
    int height = 0; // Preferred logical client height. Zero uses the measured content height.
    std::vector<Menu> menus;
    // Optional. Plain Up (-1) and Down (+1) in single-line text fields leave the caret in place.
    std::function<void(FormView&, Id, int)> onTextNavigate;
    // Optional desktop anchor for a compact chooser opened with showDialog().
    std::optional<MenuPoint> popupAt;
    FileHandler onFiles;
};

int run(Form form);

} // namespace xn::ui
