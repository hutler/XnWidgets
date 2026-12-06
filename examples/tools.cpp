#include "xn/dock.hpp"
#include "xn/extensions/nodes.hpp"
#include "xn/extensions/sequencer.hpp"
#include "edit_history.hpp"

#ifdef _WIN32
int runExample() {
#else
int main() {
#endif
    using namespace xn;
    nodes::Graph graph;
    graph.registerType({L"Сигнал", {{1,L"Значение",L"number",false}}});
    graph.registerType({L"Усиление", {{1,L"Вход",L"number",true}, {2,L"Выход",L"number",false}}});
    graph.registerType({L"Результат", {{1,L"Вход",L"number",true}}});
    graph.registerType({L"Подграф", {{1,L"Вход",L"number",true}, {2,L"Выход",L"number",false}}, true});
    const auto source = graph.add(L"Сигнал", {20,50});
    const auto group = graph.add(L"Подграф", {212,84}, L"Обработка");
    const auto output = graph.add(L"Результат", {410,50});
    graph.connect({source,1}, {group,1});
    graph.connect({group,2}, {output,1});
    graph.comment(L"Обработка сигнала", {source,group});
    auto& child = *graph.subgraph(group);
    const auto input = child.add(L"Сигнал", {18,42}, L"Вход");
    const auto gain = child.add(L"Усиление", {212,80});
    const auto result = child.add(L"Результат", {410,42}, L"Выход");
    child.connect({input,1}, {gain,1});
    child.connect({gain,2}, {result,1});
    nodes::Editor nodes(graph);
    nodes.rootLabel = L"Граф";
    nodes.backLabel = L"Назад";

    sequencer::Sequence sequence(0,240);
    auto camera = sequence.addTrack(L"Камера"), light = sequence.addTrack(L"Свет"), sound = sequence.addTrack(L"Звук");
    sequence.addClip(camera, 3, 21, L"Общий план");
    sequence.addClip(camera, 24, 43, L"Деталь");
    sequence.addClip(light, 8, 29, L"Рассвет");
    sequence.addClip(sound, 1, 38, L"Атмосфера");
    sequencer::Editor timeline(sequence);

    dock::Workspace tools(L"Инструменты");
    History history;
    demo::ModelHistory graphHistory(graph,history);
    demo::ModelHistory sequenceHistory(sequence,history);
    nodes.onEdit = [&]{ graphHistory.record(); };
    timeline.onEdit = [&](sequencer::Id){ sequenceHistory.record(); };
    auto repaint = [&]{ tools.repaint(); };
    if (!tools.addPanel({1,L"Граф",demo::withHistory(nodes.surface(),history,repaint)}) ||
        !tools.addPanel({2,L"Секвенсер",demo::withHistory(timeline.surface(),history,repaint)}) ||
        !tools.setViewMenu(L"Вид",{1,2},L"Сбросить раскладку")) return 1;
    return tools.run({{1},{2}});
}
