#include "xn/extensions/svg.hpp"
namespace {
auto doc=xn::svg::parse("<svg viewBox='0 0 1 1'/>");
auto icon=doc ? xn::svg::render(*doc,1,1) : xn::ui::IconRaster{};
}
