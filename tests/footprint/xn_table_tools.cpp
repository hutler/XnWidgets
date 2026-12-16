#include "xn/extensions/table_tools.hpp"
namespace {
int probe() {
    xn::ui::TableModel model;
    xn::table_tools::enable(model);
    return model.transfer ? 1 : 0;
}
volatile int linked=probe();
}
