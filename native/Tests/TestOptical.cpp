// Entirely synthetic inputs to the Airshift colour-only observer.
#include "OpticalSight.h"
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace air;
namespace {
void expect(bool ok,const char* s){if(!ok)throw std::runtime_error(s);}
void check(){
    OpticalSight m;
    GlassView v{{},{},0.,1000.,144.,144.,288,288};
    std::vector<uint8_t> image(288*288,0);
    auto step=[&](double focal,double pan,double elevation,double bearing,bool visible=true){
        v.time+=1./30.;v.focal=focal;v.rotation=Quat::euler(pan,elevation,.1*std::sin(v.time));
        std::fill(image.begin(),image.end(),0);
        const auto axis=v.rotation.conj().rotate(Quat::euler(bearing,0.,0.).forward());
        const auto px=v.cx+focal*axis.y/axis.x,py=v.cy-focal*axis.z/axis.x;
        if(visible)for(int y=0;y<v.height;++y)for(int x=0;x<v.width;++x)
            if(std::hypot(x+.5-px,y+.5-py)<.002*focal)image[y*v.width+x]=108;
        // A bright single speck and a connected band at the edge cannot
        // substitute for a plausible finite object in our own scene.
        image[129*288+125]=255;
        std::fill_n(image.begin(),288*10,79);
        m.ingest(v,image);
    };
    for(int i=0;i<18;++i)step(1000.,0.,0.,0.,false);
    expect(!m.active(v.time)&&!m.samples,"clutter only");
    for(int i=0;i<44;++i){
        step(i<22?1000.:2650.,.035*std::sin(.14*i),.018*std::cos(.11*i),0.);
        if(i>=3)expect(m.active(v.time)&&m.bearing.x>.99999,"body-centre drifting on zoom/pan");
    }
    expect(m.rate.length()<.003,"camera motion became apparent target motion");
    auto copy=m;
    for(int i=0;i<16;++i)m.ingest(v,image);
    expect(m.samples==copy.samples&&m.last==copy.last&&m.distance==copy.distance,"duplicate frame");
    for(int i=0;i<37;++i)step(1450.,i*.001,0.,i*.0018);
    expect(m.active(v.time)&&std::abs(m.rate.y-.054)<.008,"lateral motion");
    const double drift=m.rate.y;
    step(1000.,.5,0.,.066);
    expect(!m.active(v.time)&&!m.samples,"has left field");
    for(int i=0;i<10;++i)step(1200.,.05,0.,.066);
    expect(m.active(v.time),"new line of sight");
    for(int i=0;i<5;++i)step(1200.,.05,0.,.066,false);
    expect(!m.active(v.time)&&!m.samples,"stale visual prediction");
    for(int i=0;i<6;++i)step(1200.,0.,0.,.031);
    expect(m.active(v.time)&&!m.active(v.time+.15),"time expiry");
    m.ingest(v,{});
    expect(!m.samples,"zero length marked valid");
    expect(!m.curve.length2(),"lost signal retained a turn");
    // A pan is mixed with a gentle turn in a synthetic drawing. Neither
    // target coordinates nor velocity are inputs to the colour estimator.
    auto sweep=[](double t){return -.02+.019*t+.010*t*t;};
    const double first=v.time;
    for(int i=0;i<45;++i){
        if(i%6==2)v.time+=.007;
        const double t=v.time+1./30.-first;
        step(2600.,sweep(t)+.012*std::sin(.37*i),.003*std::cos(.17*i),sweep(t));
    }
    const auto expected=Quat::euler(sweep(v.time-first+.8),0.,0.).forward();
    const double bent=(m.projected(.8)-expected).length();
    const double straight=((m.bearing+m.rate*.8).unit()-expected).length();
    expect(m.active(v.time)&&bent<.0035&&bent<straight*.62,"visual turn estimate");
    std::cout<<"Observed curve vs tangent "<<bent<<" / "<<straight<<'\n';
    // After a short interruption, a clipped silhouette may temporarily
    // contain only a few pixels. No old direction is allowed to carry over.
    m.clear();
    for(int i=0;i<24;++i)step(1200.,.02,0.,.021);
    const double previous=m.distance;
    for(int i=0;i<5;++i)step(1200.,.02,0.,.021,false);
    expect(!m.active(v.time)&&!m.bearing.length2(),"stale mark behind occlusion");
    for(int i=0;i<5;++i){
        v.time+=1./30.;
        std::fill(image.begin(),image.end(),0);
        for(int x:{144,145})for(int y:{143,144})image[y*288+x]=117;
        m.ingest(v,image);
        if(i<2)expect(!m.active(v.time),"premature reacquisition");
    }
    expect(m.active(v.time)&&std::abs(m.distance-previous)<10.,"fragment doubled apparent distance");
    m.clear();
    for(int i=0;i<40;++i){
        v.lens.y=i*.48;
        step(2400.,-.01,0.,std::atan2(-v.lens.y,800.));
    }
    expect(m.active(v.time)&&m.rate.length()<.003,"moving camera became a moving silhouette");
    v.focal=std::numeric_limits<double>::infinity();m.ingest(v,image);
    expect(!m.samples,"invalid lens");
    // The same apparent solid angle sampled on axis and above the lens
    // in a cropped wide view. Perspective stretches the latter vertically.
    GlassView crop{{},{},0.,1800.,268.,268.,536,536};
    std::vector<uint8_t> patch(crop.width*crop.height);
    auto exposed=[&](int rows,int contrast){
        std::fill(patch.begin(),patch.end(),0);
        for(int y=268-rows/2;y<268+rows/2;++y)for(int x=263;x<273;++x)
            patch[y*crop.width+x]=uint8_t(contrast);
        for(int i=0;i<8;++i){crop.time+=1./30.;m.ingest(crop,patch);}
    };
    exposed(10,109);
    expect(m.active(crop.time),"centred crop");
    const double frontal=m.distance;
    m.clear();
    crop.cy+=612.;crop.boreOffsetY=-612.;
    exposed(12,39);
    expect(!m.active(crop.time)&&!m.samples,"haze without a dark core");
    exposed(12,61);
    expect(m.active(crop.time)&&std::abs(m.bearing.z/m.bearing.x-.34)<.0001,"off-axis crop ray");
    expect(std::abs(m.distance/frontal-1.)<.025,"wide projection changed visual range");
    exposed(12,39);
    expect(!m.active(crop.time)&&!m.samples,"faint edge sustained a mark");
    std::cout<<"PASS pan, zoom, angular velocity "<<drift<<" rad/s, no data, loss, re-entry and expiry\n";
}
}
int main(){
    try{check();}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
