#include "xn/extensions/file_dialogs.hpp"
namespace {
xn::file_dialogs::Dialog picker{xn::file_dialogs::Mode::open};
auto content=picker.form();
}
