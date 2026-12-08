#pragma once
#include "xn/extensions/i18n.hpp"
#include <filesystem>

namespace xn::i18n {
// Read a UTF-8 object mapping keys to strings. On parse or validation failure the catalog is unchanged.
bool loadJson(Catalog& catalog, std::string language, const std::filesystem::path& file, std::string& error);
}
