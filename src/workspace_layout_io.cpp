#include "dock_layout_file.hpp"
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#endif

namespace xn::dock::detail {
bool configureLayoutPath(std::filesystem::path& destination, std::filesystem::path path) {
    if (!path.empty()) {
        std::error_code error;
        path = std::filesystem::absolute(path, error);
        if (error || !path.has_filename()) return false;
    }
    destination = std::move(path);
    return true;
}

std::vector<WindowLayout> loadLayout(const std::filesystem::path& path, const std::vector<PanelId>& panels) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    auto length = input.tellg();
    if (length <= 0 || length > static_cast<std::streamoff>(layoutByteLimit)) return {};
    std::string bytes(static_cast<size_t>(length), '\0');
    input.seekg(0);
    return input.read(bytes.data(), bytes.size()) ? decodeLayout(bytes, panels) : std::vector<WindowLayout>{};
}

bool replaceLayout(const std::filesystem::path& path, const std::vector<WindowSnapshot>& windows) {
    const auto bytes = encodeLayout(windows);
    if (bytes.empty()) return false;
    std::error_code error;
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), error);
    if (error) return false;
#ifdef _WIN32
    auto temporary = path;
    temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64()) + L".tmp";
    HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool complete = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
                          written == bytes.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (complete && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(temporary.c_str());
    return false;
#else
    std::string temporary = path.string() + ".XXXXXX";
    const int fd = mkstemp(temporary.data());
    if (fd < 0) return false;
    size_t written = 0;
    while (written < bytes.size()) {
        const auto count = write(fd, bytes.data() + written, bytes.size() - written);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) break;
        written += static_cast<size_t>(count);
    }
    const bool complete = written == bytes.size() && fsync(fd) == 0;
    const bool closed = close(fd) == 0;
    if (complete && closed && std::rename(temporary.c_str(), path.c_str()) == 0) return true;
    unlink(temporary.c_str());
    return false;
#endif
}
} // namespace xn::dock::detail
