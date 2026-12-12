#pragma once

#include "xn/ui.hpp"
#include <cstddef>
#include <cstdint>

namespace xn::thumbnails {
using Image = std::shared_ptr<const ui::Icon>;

struct Key {
    ui::Id id;
    std::uint64_t version;
    int pixels; // Physical side requested by TileItems::thumbnail.
};

struct Request {
    Key key;
    // Deliver once on the UI thread. True means a new image can be painted.
    // A null image records a failed load. Late or duplicate replies are harmless.
    std::function<bool(Image)> complete;
};

struct Stats {
    std::size_t bytes, images, queued, inFlight;
};

// One cache per view. The application schedules work and owns the returned requests.
// Call all methods, including Request::complete, on the same thread as the view.
class Cache {
public:
    // The byte budget counts retained pixel buffers, including all DPI variants.
    // requestLimit bounds queued requests, outstanding requests and failed keys separately.
    explicit Cache(std::size_t byteBudget, std::size_t requestLimit = 128);
    Cache(const Cache&) = delete;
    Cache& operator=(const Cache&) = delete;

    // A miss returns nullptr for the tile placeholder. The latest lookup for an ID
    // supersedes any previous version or pixel size and prioritizes visible tiles.
    Image lookup(Key key);
    std::optional<Request> take();
    void invalidate(ui::Id id);
    void clear();
    Stats stats() const;

private:
    struct Data;
    std::shared_ptr<Data> data_;
};
} // namespace xn::thumbnails
