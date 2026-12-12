#include "xn/extensions/automation.hpp"

namespace {
using namespace xn::automation;
Session session({{{1,0},Kind::panel,L"Objects",[]{ return State{}; }}});
volatile auto count = session.snapshot().entries().size();
}
