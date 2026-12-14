#include "xn/extensions/svg.hpp"
#include <fstream>
#include <cstdio>
#define CHECK(x) do { if (!(x)) {std::fprintf(stderr,"check failed at %d: %s\n",__LINE__,#x);return 1;} } while(false)
using namespace xn;
int main() {
    std::string error;
    auto d=svg::parse(R"xml(<?xml version="1.0"?><svg viewBox="1 2 20 20">
        <!-- Icon --> <g transform="translate(1 2)" fill="currentColor">
            <rect width="20" height="20" rx="4"/>
        </g></svg>)xml",&error);
    CHECK(d && error.empty());
    svg::IconCache icons(*d,2);
    auto a=icons.get(16,1.5,0x775533);
    CHECK(a && a->width==24 && a->pixels[300]==0xff775533 && !a->pixels[0]);
    CHECK(icons.get(24,1,0x775533)==a);
    auto b=icons.get(24,1,0x112233);
    CHECK(b && b!=a && b->pixels[300]==0xff112233);
    CHECK(icons.get(16,1.5,0x775533)==a && icons.get(16,1,0x112233)->width==16);
    CHECK(icons.size()==2 && b!=icons.get(24,1,0x112233) && !icons.get(1025,1,0));
    auto wide=svg::render(*d,60,20,0xff00ff);
    CHECK(wide.pixels[630]==0xffff00ff && !wide.pixels[610]);
    d=svg::parse(R"xml(<svg width="64" height="64">
    <defs>
      <linearGradient id="l" gradientUnits="userSpaceOnUse" x2="64">
        <stop offset="0" stop-color="#f00"/><stop offset="100%" stop-color="currentColor" stop-opacity=".5"/>
      </linearGradient>
      <radialGradient id="r" gradientUnits="userSpaceOnUse" cx="30" cy="30" r="20">
        <stop stop-color="#fff"/><stop offset="1" stop-color="#111"/>
      </radialGradient>
    </defs>
    <circle cx="30" cy="30" r="24" fill="url(#r)"/>
    <path d="M1 1h60v60H1z m4 4 20,0 0,20z" fill-rule="evenodd" fill="url(#l)"/>
    <g fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round">
      <path d="M1 30q5 -8 10 0t10 0c2-8 8-8 10 0s8 8 10 0a10 10 30 0 1 20 0"/>
      <polygon points="5,5 12,5 12,15" transform="translate(3 3) rotate(45 10 10) scale(1.2)"/>
      <ellipse cx="22" cy="15" rx="8" ry="3"/>
      <line x2="56" y2="56" stroke-opacity="0.5"/>
    </g></svg>)xml",&error);
    CHECK(d && d->shapes.size()==6);
    auto source=svg::write(*d);
    auto round=svg::parse(source);
    CHECK(round && round->shapes.size()==6);
    auto image=svg::render(*d,128,128,0x0099ff);
    CHECK(image.valid() && image.pixels==svg::render(*round,128,128,0x0099ff).pixels);
    const auto file=std::filesystem::current_path()/"xn-svg-roundtrip.tmp";
    { std::ofstream out(file); out<<source; }
    CHECK(svg::load(file,&error));
    std::filesystem::remove(file);
    CHECK(!svg::load(file,&error) && !error.empty());
    for (std::string input:{"<script/>","<image href='file:///abc'/>","<path d='M1,1 L1e'/>",
        "<path d='M0 0A1 2 0 3 2 4 5'/>","<g></path>","<g style='fill:red'/>","<g fill='url(http://example.com)'/>",
        "<g transform='scale(0)'/>","<g id='&x;'/>","<g fill='#xxq'/>","<path d='M 0 0Z1'/>","<rect width='-1' height='1'/>"}) {
        CHECK(!svg::parse("<svg viewBox='0 0 1 1'>"+input+"</svg>",&error) && !error.empty());
    }
    CHECK(!svg::parse("<!DOCTYPE svg><svg/>") && !svg::parse(std::string(1048577,' ')));
}
