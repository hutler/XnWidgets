#pragma once
#include "desktop_host.hpp"
#include "xn/ui.hpp"

namespace xn::ui {
bool supportsDesktopForm(const Form& form);
std::unique_ptr<FormView> mountDesktopForm(Form form, desktop::Window& window);
}
