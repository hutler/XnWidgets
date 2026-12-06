#pragma once

#include "xn/ui.hpp"
#include <windows.h>

namespace xn::ui::win32 {
// Modeless child form. The host positions the HWND and routes dialog navigation
// with IsDialogMessageW. The controls may move together to another PMv2 host.
class EmbeddedForm : public FormView {
public:
    virtual HWND window() const = 0;
};
std::unique_ptr<EmbeddedForm> embed(HWND parent, Form form);
}
