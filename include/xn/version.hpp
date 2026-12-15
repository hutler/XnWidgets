#pragma once

// Rebuild consumers of public C++ structures when the ABI revision changes.
// This marker does not cover compiler, standard library or runtime settings.
#define XN_VERSION_MAJOR 0
#define XN_VERSION_MINOR 54
#define XN_VERSION_PATCH 0
#define XN_ABI_REVISION 1

namespace xn::version {
inline constexpr int major=XN_VERSION_MAJOR;
inline constexpr int minor=XN_VERSION_MINOR;
inline constexpr int patch=XN_VERSION_PATCH;
inline constexpr int abiRevision=XN_ABI_REVISION;
}
