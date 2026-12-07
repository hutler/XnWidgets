#pragma once
#include "xn/extensions/skins.hpp"
#include <stdexcept>

namespace xn::skins::detail {
inline void require(bool condition, const char* message) {
    if (!condition) throw std::invalid_argument(message);
}
std::filesystem::path resource(const std::filesystem::path& directory,
                               const std::filesystem::path& name, std::uintmax_t maxBytes);
}
