#pragma once
#include <X11/Xlib.h>
#include <algorithm>
#include <optional>
#include <string>

namespace xn::desktop {
// Offsets are UTF-8 byte positions on character boundaries, including after the last character.
struct TextCursor {
    size_t anchor = 0, caret = 0, firstLine = 0;
    int scrollX = 0;
    size_t begin() const { return std::min(anchor,caret); }
    size_t end() const { return std::max(anchor,caret); }
    void move(size_t position, bool extend) { caret = position; if (!extend) anchor = caret; }
    bool replace(std::string& value, std::string input, bool multiline, int limit);
};
size_t nextCharacter(const std::string& text, size_t index);
size_t previousCharacter(const std::string& text, size_t index);
size_t lineStart(const std::string& text, size_t index);
size_t lineEnd(const std::string& text, size_t index);

class TextServices {
    Display* display_;
    ::Window window_;
    XIM method_ = nullptr;
    XIC context_ = nullptr;
    Atom clipboard_, utf8_, targets_, transfer_, incr_;
    std::string copied_, incoming_;
    int recipient_ = -1;
    Time requestTime_ = CurrentTime;
    bool incremental_ = false, latin1_ = false;
public:
    TextServices(Display*, ::Window);
    ~TextServices();
    void focus(bool);
    std::string lookup(XKeyEvent&, KeySym&);
    void copy(const std::string&, Time);
    // Same-thread transfers complete immediately. Other owners reply via selection().
    std::optional<std::string> paste(int field,Time);
    static void nextDialogEvent(Display*,XEvent&);
    void cancelPaste();
    // Returns a field index only when its pending paste is complete.
    int selection(XEvent&, std::string& result);
};
}
