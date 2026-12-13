#include "xn/ui.hpp"
#include <cmath>
#include <utility>

namespace {
using namespace xn::ui;
enum Field { columns = 1, rows, name, job, previewName, previewJob, widths, heights, reset };
constexpr double leftShare = 0.42, topShare = 0.55;

std::wstring proportions(double ratio) {
    const auto first = std::lround(100 * ratio);
    return std::to_wstring(first) + L" / " + std::to_wstring(100 - first) + L" %";
}

Form splitterDemo() {
    Form form;
    form.title = L"Разделители — XnWidgets";
    form.width = 680;
    form.height = 356;
    auto fields = column({
        label(L"&Имя"), textField(name, L"Анна", 32),
        label(L"&Должность"), textField(job, L"Дизайнер", 48)
    });
    auto preview = column({label(L"Предпросмотр карточки"), label(L"Анна", previewName),
                           label(L"Дизайнер", previewJob)});
    auto sizes = column({
        label(L"Заданные пропорции"),
        label(L"Слева / справа   " + proportions(leftShare), widths),
        label(L"Сверху / снизу   " + proportions(topShare), heights)
    });
    auto right = splitter(rows, Axis::vertical, std::move(preview), std::move(sizes), {topShare, 80, 80});
    form.content = column({
        splitter(columns, Axis::horizontal, std::move(fields), std::move(right), {leftShare, 145, 190}),
        row({label(L"Потяните границу мышью или используйте стрелки."), space(), button(reset, L"Сбросить размеры")})
    }, 16);
    form.onChange = [](FormView& view, Id id) {
        if (id == name) view.setText(previewName, view.text(name));
        if (id == job) view.setText(previewJob, view.text(job));
        if (id == columns) view.setText(widths, L"Слева / справа   " + proportions(*view.splitRatio(columns)));
        if (id == rows) view.setText(heights, L"Сверху / снизу   " + proportions(*view.splitRatio(rows)));
    };
    form.onAction = [](FormView& view, Id id) {
        if (id != reset) return;
        view.setSplitRatio(columns, leftShare);
        view.setSplitRatio(rows, topShare);
    };
    return form;
}
}

#ifdef XN_SHOWCASE
#include "showcase/shared.hpp"
xn::ui::Form demo::splitterPreview() { return splitterDemo(); }
#else
int runExample() {
    return xn::ui::run(splitterDemo());
}
#endif
