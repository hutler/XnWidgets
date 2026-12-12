# Bounded tile thumbnails

Link `xn_thumbnails` and include `<xn/extensions/thumbnails.hpp>`. The cache handles requests, image retention and invalidation. The application supplies the asset versions, work queue and image source. It can reuse its existing decoder or renderer. The cache starts no threads and performs no file access.

## Try Content Browser

Open `XnContentBrowser`. Select **Oak** and press **10 000** or **Ctrl+L** to switch from 20 samples to the full library. Both collections include Oak. Scroll quickly or press End, change **Размер плиток** and reverse the list with **Обновить список**. The selected asset follows its ID. Switching back retains selections shared by both collections. Mesh entries intentionally keep the built-in placeholder.

The [demo](../examples/content_browser.cpp) generates swatches from integer keys. It holds up to four requests for one UI tick, delivers them in reverse order and refreshes once per batch. This simulates delayed replies without a filesystem or thread pool.

## Connect a provider

Keep one cache per view. Declare it alongside the model before creating the form. Here `revision(id)` reads an authoritative version from the application.

```cpp
namespace thumb = xn::thumbnails;
thumb::Cache cache(8 * 1024 * 1024, 128);
xn::ui::TileItems assets;
assets.items = {{101, L"Oak", L"Texture"}, {205, L"Stone", L"Material"}};
assets.thumbnail = [&](xn::ui::Id id, int pixels) {
    return cache.lookup({id, revision(id), pixels});
};
```

The paint callback sees only visible tiles. A miss returns a null pointer for the standard placeholder. Repeated lookups reuse the pending request or cached image. The most recently painted requests move to the front of the queue, ahead of older offscreen work. A new version or pixel size for an ID supersedes its earlier request.

Pull work outside paint when your queue has room. This example uses application callbacks `queue.submit`, `renderPreview` and `postToUi`. The latter two must remain valid until delivery.

```cpp
if (auto job = cache.take()) {
    queue.submit([job = std::move(*job)] {
        auto image = renderPreview(job.key); // Immutable shared_ptr<const xn::ui::Icon>.
        postToUi([job, image = std::move(image)] {
            if (job.complete(image)) requestTileRepaint();
        });
    });
}
```

Only image production belongs on a worker. Perform all cache operations, including completion, on the owning UI thread. Implement `requestTileRepaint()` by calling `tiles->refresh()` on the still-mounted view, preferably once per batch. The completion holds a weak reference to the cache. Avoid capturing raw window pointers in delayed callbacks.

## Lifetime and limits

- Finish every accepted job, including on failure. Use `job.complete({})` for a failed load. It keeps a placeholder until the failed key is invalidated, superseded or evicted. A duplicate, failed or stale completion returns false.
- Call `cache.invalidate(id)` on deletion, a source change outside paint or an explicit retry. Call `cache.clear()` when replacing the folder, retiring a view or invalidating all jobs. Old callbacks are safe even if an identical key is issued again. A simple reorder needs no cache reset.
- The budget measures allocated pixel capacity across the base image and its DPI variants. Choose enough space for the visible working set. Entries are evicted in least-recently-used order. An individual image exceeding the budget is rejected without displacing other images. Source buffers, external references, allocator overhead and metadata are outside that pixel budget.
- The second constructor argument limits each of the waiting, in-flight and failed-key lists. When full, the waiting list drops the oldest request. `take()` pauses at the in-flight limit. Invalidating a key retires its ticket immediately. The application remains responsible for bounding or cancelling any work already handed to its own queue.
- Use `cache.stats()` to inspect retained bytes, image count, queued requests and in-flight requests. A zero-byte budget disables requests.

## Verify

Run `ctest --test-dir build -C Release -R "thumbnail|tile_grid|content_browser" --output-on-failure --no-tests=error`. Use `xvfb-run -a` on headless Linux. The [model test](../tests/thumbnails.cpp) scrolls through 10,000 entries without a display and checks request coalescing, eviction, stale replies and memory limits. `XnContentBrowser --thumbnail-check` uses mounted controls to change folders, jump through the library, reverse the list, resize tiles, replace a version and close with a pending reply. It returns zero on success.
