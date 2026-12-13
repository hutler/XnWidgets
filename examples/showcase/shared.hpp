#pragma once
#include "xn/dock.hpp"

// The host runs synchronously while the example's models and callbacks are alive.
namespace demo {
inline constexpr int labForm=1, labPreview=2;
using LabHost=std::function<int(xn::dock::Workspace&,xn::dock::WorkspaceEvents&)>;
int withLab(const LabHost& host);
xn::dock::Surface gizmoPreview();
xn::ui::Form splitterPreview();
}
xn::ui::Form galleryForm();
