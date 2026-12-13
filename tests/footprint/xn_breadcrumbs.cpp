#include "xn/extensions/breadcrumbs.hpp"

namespace {
xn::Breadcrumbs path;
const bool ready=path.setPath({{1,L"Root"}});
}
