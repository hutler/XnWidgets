#pragma once
#include <xn/ui.hpp>

// Shared by the optional table tools and test host. No parser or transaction dependency.
namespace xn::table_tools {
using Range=ui::TableRange;

struct Error {
    int row, column; // Absolute display coordinates, including the first cell outside the table.
    std::wstring message;
};
struct Result {
    Range range;
    std::optional<Error> error;
    explicit operator bool() const { return !error; }
};
}
