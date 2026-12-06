#include "xn/history.hpp"

int main() {
    xn::History history(2);
    int value = 0;
    auto apply = [&](int next, int group = 0) {
        int previous = value;
        value = next;
        history.record([&,previous]{ value = previous; return true; },[&,next]{ value = next; return true; },group);
    };
    apply(1,1); apply(2,1);
    if (!history.undo() || value || history.canUndo() || !history.redo() || value != 2) return 1;
    history.endGroup();
    apply(3,1); apply(4);
    if (!history.undo() || value != 3 || !history.undo() || value != 2 || history.canUndo()) return 2;
    apply(5);
    if (history.canRedo()) return 3;
    bool allow = false;
    history.record([&]{ return allow && !history.undo(); },[]{return true;});
    if (history.undo() || !history.canUndo() || history.canRedo()) return 4;
    allow = true;
    return history.undo() && history.canRedo() ? 0 : 5;
}
