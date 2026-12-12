#include "xn/extensions/thumbnails.hpp"

namespace {
xn::thumbnails::Cache cache(1024);
const auto image = cache.lookup({1,1,16});
volatile bool queued = cache.take().has_value();
}
