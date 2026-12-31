#include "Panel.h"
#include <algorithm>
#include <cmath>
namespace air {
const std::vector<std::uint32_t>& Panel::blankGlass() {
    static const auto glass=[] {
        std::vector<std::uint32_t> pixels(Width*Height);
        for(int y=0;y<Height;++y)for(int x=0;x<Width;++x){
            const double u=(x+.5)/Width,v=(y+.5)/Height;
            const double light=(1.-v)*(.55+.45*(1.-std::abs(2.*u-1.)));
            const unsigned shade=unsigned(12.*light)+unsigned(5.*std::clamp(1.-std::abs(u+.65*v-.39)*8.,0.,1.));
            pixels[y*Width+x]=0xff000000u|(5+shade)|((10+shade)<<8)|((14+shade)<<16);
        }
        return pixels;
    }();
    return glass;
}
}
