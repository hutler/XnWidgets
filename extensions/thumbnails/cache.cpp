#include "xn/extensions/thumbnails.hpp"
#include <list>
#include <map>
#include <stdexcept>

namespace xn::thumbnails {
namespace {
// Count allocated pixel capacity, including spare capacity in a producer's vector.
// Check against the remaining budget before multiplying to avoid overflow.
std::size_t cost(const ui::Icon& image, std::size_t budget) {
    std::size_t bytes = 0;
    auto add = [&](const ui::IconRaster& raster) {
        const auto count = raster.pixels.capacity();
        if (count > (budget - bytes) / sizeof(std::uint32_t)) return false;
        bytes += count * sizeof(std::uint32_t);
        return true;
    };
    if (!add(image)) return 0;
    for (const auto& variant : image.variants) if (!add(variant)) return 0;
    return bytes;
}
}

struct Cache::Data {
    using Order = std::list<ui::Id>;
    struct Slot {
        Key key;
        Order* order;
        Order::iterator position;
        std::uint64_t ticket = 0;
        Image image;
        std::size_t bytes = 0;
    };

    Data(std::size_t budget, std::size_t limit) : budget(budget), limit(limit) {}
    const std::size_t budget, limit;
    std::size_t bytes = 0;
    std::uint64_t sequence = 0;
    Order waiting, loading, ready, failed;
    std::map<ui::Id,Slot> slots;

    void touch(Slot& slot, Order& order) {
        order.splice(order.begin(), *slot.order, slot.position);
        slot.order = &order;
    }
    void erase(ui::Id id) {
        auto it = slots.find(id);
        if (it == slots.end()) return;
        auto& slot = it->second;
        bytes -= slot.bytes;
        slot.order->erase(slot.position);
        slots.erase(it);
    }
    bool finish(ui::Id id, std::uint64_t ticket, Image image) {
        auto it = slots.find(id);
        if (it == slots.end()) return false;
        auto& slot = it->second;
        if (slot.order != &loading || slot.ticket != ticket) return false;
        const auto size = image && image->rasterFor(slot.key.pixels) ? cost(*image,budget) : 0;
        if (!size) {
            // Avoid retrying a broken or oversized asset on every repaint.
            touch(slot,failed);
            if (failed.size() > limit) erase(failed.back());
            return false;
        }
        while (bytes > budget - size) erase(ready.back());
        slot.bytes = size;
        slot.image = std::move(image);
        bytes += size;
        touch(slot,ready);
        return true;
    }
};

Cache::Cache(std::size_t byteBudget, std::size_t requestLimit)
    : data_(std::make_shared<Data>(byteBudget,requestLimit)) {
    if (!requestLimit) throw std::invalid_argument("Thumbnail request limit must be positive");
}

Image Cache::lookup(Key key) {
    auto& d = *data_;
    if (!d.budget || key.id <= 0 || key.pixels <= 0) return {};
    auto it = d.slots.find(key.id);
    if (it != d.slots.end()) {
        auto& slot = it->second;
        if (slot.key.version == key.version && slot.key.pixels == key.pixels) {
            d.touch(slot,*slot.order);
            return slot.image;
        }
        d.erase(key.id);
    }
    if (d.waiting.size() == d.limit) d.erase(d.waiting.back());
    d.waiting.push_front(key.id);
    d.slots.emplace(key.id,Data::Slot{key,&d.waiting,d.waiting.begin()});
    return {};
}

std::optional<Request> Cache::take() {
    auto& d = *data_;
    if (d.waiting.empty() || d.loading.size() == d.limit) return {};
    auto& slot = d.slots.at(d.waiting.front());
    d.touch(slot,d.loading);
    slot.ticket = ++d.sequence;
    return Request{slot.key,[owner=std::weak_ptr<Data>(data_),id=slot.key.id,ticket=slot.ticket](Image image) {
        auto data = owner.lock();
        return data && data->finish(id,ticket,std::move(image));
    }};
}

void Cache::invalidate(ui::Id id) { data_->erase(id); }

void Cache::clear() {
    // Drop the epoch as well as its entries. Even a reissued identical key gets a new owner.
    data_ = std::make_shared<Data>(data_->budget,data_->limit);
}

Stats Cache::stats() const {
    const auto& d = *data_;
    return {d.bytes,d.ready.size(),d.waiting.size(),d.loading.size()};
}
} // namespace xn::thumbnails
