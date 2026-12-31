// The artwork slot in the original canopy meshes must be inert.
#include "Panel.h"
#include <iostream>
#include <type_traits>
#include <algorithm>
using air::Panel;
template<typename T> concept HasRefresh=requires{ &T::update; };
static_assert(!std::is_constructible_v<Panel> && !HasRefresh<Panel>);
int main(){
    const auto& glass=Panel::blankGlass();
    if(glass.size()!=Panel::Width*Panel::Height||&glass!=&Panel::blankGlass())return 1;
    for(auto c:glass){
        const unsigned r=c&255,g=(c>>8)&255,b=(c>>16)&255;
        if((c>>24)!=255 || r+5!=g || g+4!=b || b>31)return 2;
    }
    for(int y=0;y<Panel::Height;++y)for(int x=0;x<Panel::Width;++x){
        const int at=y*Panel::Width+x;
        const auto contrast=[&](int k){
            return std::abs(int(glass[at]&255)-int(glass[at-k]&255));
        };
        if((x&&contrast(1)>2)||(y&&contrast(Panel::Width)>2))return 3;
    }
    std::cout<<"PASS static cockpit glass, "<<glass.size()<<" dark texels, no labels, no update path\n";
}
