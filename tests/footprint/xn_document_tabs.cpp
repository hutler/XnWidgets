#include "xn/extensions/document_tabs.hpp"

namespace {
xn::document_tabs::Tabs tabs({});
volatile bool dirty=tabs.add(17,L"Notes") && tabs.setModified(17) && tabs.modified(17);
}
