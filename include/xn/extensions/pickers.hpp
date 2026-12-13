#pragma once
#include "xn/extensions/search_field.hpp"
#include <map>

namespace xn {
struct PickerLabels {
    std::wstring title=L"Choose", choose=L"Select", cancel=L"Cancel", clear=L"Clear",
                 unset=L"None", reset=L"Reset filter", heading=L"Name";
    ui::Theme theme;
};

// Items and thumbnails are supplied by the application. 0 is an explicit clear.
class Picker {
public:
    enum class Mode { assets, list };
    Picker(Mode mode,ui::TileItems items,PickerLabels labels={});
    std::vector<ui::Id> matches(std::wstring_view query) const;
    ui::Widget field(ui::Id button,ui::Id value) const;
    // The returned form owns its filter state. Keep the picker alive until it closes.
    ui::Form dialog(ui::Id current,std::function<void(ui::Id)> accept) const;
    // Cancel returns nullopt. The caller decides whether to commit the result.
    std::optional<ui::Id> show(ui::FormView& owner,ui::Id button,ui::Id current) const;
    std::wstring caption(ui::Id value) const;
private:
    Mode mode_;
    ui::TileItems items_;
    PickerLabels labels_;
    std::vector<std::wstring> keys_;
    std::map<ui::Id,size_t> indices_;
    ui::TableRows rows(const std::vector<ui::Id>& ids) const;
    ui::TileItems tiles(const std::vector<ui::Id>& ids) const;
};
} // namespace xn
