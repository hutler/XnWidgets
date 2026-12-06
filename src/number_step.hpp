#pragma once

#include "xn/ui.hpp"

namespace xn::ui {
// An incomplete draft or a step beyond an endpoint leaves the text untouched.
std::optional<std::wstring> steppedNumberText(std::wstring_view text, const NumberRange& range, bool increase);
}
