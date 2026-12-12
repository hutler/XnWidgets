#include "xn/extensions/commands.hpp"

namespace {
volatile int calls = 0;
const bool invoked = xn::commands::Catalog({{{1, L"Add"}, [] { ++calls; }}}).invoke(1);
}
