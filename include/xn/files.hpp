#pragma once
#include <functional>
#include <string>
#include <vector>

namespace xn {
enum class FilePhase { enter,move,leave,drop };
struct FileEvent {
    FilePhase phase;
    int x,y; // Logical client coordinates.
    std::vector<std::string> formats;
    std::vector<std::wstring> paths; // Local paths only, delivered on drop.
};
// Return true to accept a copy. A rejected enter prevents requesting the payload.
using FileHandler=std::function<bool(const FileEvent&)>;
}
