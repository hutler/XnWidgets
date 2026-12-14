#pragma once
#include "xn/extensions/vector.hpp"
#include <filesystem>

namespace xn::svg {
// Static UI artwork. See docs/vector-studio.md for the supported subset.
struct Document {
    vg::Rect viewBox{};
    vg::Scene shapes;
};
std::optional<Document> parse(std::string_view source,std::string* error=nullptr);
std::optional<Document> load(const std::filesystem::path&,std::string* error=nullptr);
std::string write(const Document&); // Empty if the document cannot be represented.
vg::Transform fit(vg::Rect box,double width,double height);
ui::IconRaster render(const Document&,int width,int height,ui::Color currentColor=0);

// Owns one immutable document. Replace the cache when changing the source.
class IconCache {
public:
    explicit IconCache(Document document,size_t capacity=8);
    std::shared_ptr<const ui::Icon> get(int logicalSide,double pixelScale,ui::Color currentColor);
    size_t size() const { return entries_.size(); }
private:
    struct Entry { int pixels; ui::Color color; std::shared_ptr<const ui::Icon> icon; };
    Document document_;
    size_t capacity_;
    std::vector<Entry> entries_;
};
}
