#pragma once
#include "catalog.hpp"
#include "../edit_history.hpp"
#include "xn/extensions/nodes.hpp"
#include "xn/extensions/sequencer.hpp"
#include "xn/extensions/curves.hpp"
#include "xn/extensions/gradient.hpp"
#include "xn/extensions/range_slider.hpp"

namespace showcase {
struct Editors {
    nodes::Graph model;
    nodes::Editor nodes{model};
    sequencer::Sequence sequence{0,180};
    sequencer::Editor timelineEditor{sequence};
    curves::Editor bezier;
    gradient::Editor gradient;
    range::Slider range;
    History graphs,clips;
    std::optional<demo::ModelHistory<xn::nodes::Graph>> graphHistory;
    std::optional<demo::ModelHistory<sequencer::Sequence>> sequenceHistory;

    Editors() {
        model.registerType({L"Вход",{{1,L"Сигнал",L"number",false}}});
        model.registerType({L"Фильтр",{{1,L"Вход",L"number",true},{2,L"Выход",L"number",false}},true});
        model.registerType({L"Выход",{{1,L"Значение",L"number",true}}});
        const auto start=model.add(L"Вход",{6,48});
        const auto group=model.add(L"Фильтр",{193,104},L"Обработка");
        const auto end=model.add(L"Выход",{58,242});
        model.connect({start,1},{group,1});model.connect({group,2},{end,1});
        auto& child=*model.subgraph(group);
        const auto a=child.add(L"Вход",{10,60});
        const auto b=child.add(L"Выход",{206,100});
        child.connect({a,1},{b,1});
        nodes.rootLabel=L"Граф";nodes.backLabel=L"Назад";

        auto camera=sequence.addTrack(L"Камера"),light=sequence.addTrack(L"Свет"),audio=sequence.addTrack(L"Звук");
        sequence.addClip(camera,1,16,L"План");sequence.addClip(camera,20,36,L"Деталь");
        sequence.addClip(light,6,26,L"Закат");sequence.addClip(audio,2,34,L"Ветер");
        graphHistory.emplace(model,graphs);sequenceHistory.emplace(sequence,clips);
        nodes.onEdit=[this]{graphHistory->record();};
        timelineEditor.onEdit=[this](sequencer::Id){sequenceHistory->record();};
        auto ramp=gradient.value();
        ramp.add(.4,{0x32d4b8});ramp.add(.73,{0xf5c272});gradient.setValue(ramp);
        range.setValue({.2,.8});
    }
    dock::Surface interval() {
        auto panel=range.surface();
        panel.paint=[this](dock::Canvas& c,int w,int h,const ui::Palette& p) {
            range.paint(c,w,h,p);
            if (h<=100 || w<=34) return;
            c.text(16,60,w-32,26,L"Градиент через кривую Безье",p.text);
            const auto part=range.displayed();
            for (int x=16;x<w-16;++x) {
                double position=part.first+(part.last-part.first)*(x-16)/(w-33);
                auto color=gradient.value().sample(bezier.value().valueAt(position));
                ui::Color rgb=0;
                for (int shift:{0,8,16}) {
                    double front=(color.rgb>>shift)&255,back=(p.surface>>shift)&255;
                    rgb|=ui::Color(std::lround(back+(front-back)*color.alpha))<<shift;
                }
                c.fill(x,92,1,std::min(h-96,110),rgb);
            }
        };
        return panel;
    }
};
} // namespace showcase
