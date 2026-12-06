#include "desktop_host.hpp"

int main() {
    int calls = 0;
    int result = xn::desktop::open("Window test", 320, 180, [&](xn::desktop::Window& window) {
        ++calls;
        window.setTitle("Window ready");
        window.close();
    });
    return result || calls != 1;
}
