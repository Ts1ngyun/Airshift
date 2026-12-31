// Extra visual QA. Since the eye is rigid, one mesh projection per
// optical setup plus the common offset exactly bounds the whole rigid body.
#include "Jet.h"
#include "FlightModels.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
using namespace air;
namespace fs=std::filesystem;

int main(int argc,char** argv) {
    if(argc!=4)return 1;
    Jet j;
    const fs::path data=argv[1];
    if(!j.load(argv[2]))throw std::runtime_error("flight data");
    const char* names[]={"jet","Viewer_scout","Viewer_heavy","Viewer_transport"};
    std::ofstream out(argv[3]);
    out<<std::setprecision(13)<<"model,follow,fov,armx,armz,top,bottom,left,right,coverHeight,coverWidth\n";
    int count=0;
    for(int id=0;id<4;++id) {
        Model model;
        j.cfg.aircraft=id;
        if(!model.load(data/"Models"/(std::string(names[id])+".asmesh"),id==0))return 1;
        const Part* body=model.find("body");
        if(!body)for(const auto& part:model.parts){
            if(part.keys.empty()&&part.flex.empty()&&!part.start&&!part.end&&
               (!body||part.geo.vertices.size()>body->geo.vertices.size()))body=&part;
        }
        if(!body)return 1;
        // All selectable integral vertical FOV values, plus the pre-existing
        // narrow preset tested by TestMotionClearance.
        for(double follow:{0.,100.,135.,150.})for(int angle=35;angle<=110;++angle) {
            if(angle>35&&angle<45)continue;
            const double fov=angle;
            j.cfg.follow=follow;j.cfg.fov=fov;
            j.reset({});
            auto c=j.camera();c.offsetX=c.offsetY=0;
            double top=1.e8,bottom=-1.e8,left=1.e8,right=-1.e8;
            for(auto v:body->geo.vertices) {
                double x,y;
                if(!c.project({v.x,v.y,v.z},1920,1080,x,y))throw std::runtime_error("clipped");
                top=std::min(top,y);bottom=std::max(bottom,y);left=std::min(left,x);right=std::max(right,x);
            }
            double xlo=1.e6,xhi=-1.e6,ylo=1.e6,yhi=-1.e6;
            for(int mode=0;mode<3;++mode) {
                j.reset({0,0,750});
                for(int t=0;t<1500;++t) {
                    JetInput u;
                    if(mode==0) {
                        u.boost=t<810||t>1250;
                        u.throttle=t<800?1.:-.27;
                        u.mode=t==850||t==1230;
                        u.pitch=t<100?0.:t<315?1.:t<760?-1.:t<930?.84:t<1290?-.61:.34;
                        u.roll=t>=745&&t<985?.81:t>=985&&t<1309?-.42:0;
                        u.yaw=t>=702&&t<1040?.8:t>=1040&&t<1296?-.65:0;
                    }else if(mode==1)u.pitch=t<920?1:-1;
                    else {u.roll=t<670?1:-1;u.yaw=t>=880?.63:0.;}
                    j.step(u);
                    const auto eye=j.camera();
                    xlo=std::min(xlo,eye.offsetX);xhi=std::max(xhi,eye.offsetX);
                    ylo=std::min(ylo,eye.offsetY);yhi=std::max(yhi,eye.offsetY);
                }
            }
            out<<names[id]<<','<<follow<<','<<fov<<','<<c.pos.x<<','<<c.pos.z<<','<<top-1080*yhi<<','
               <<bottom-1080*ylo<<','<<left+1080*xlo<<','<<right+1080*xhi<<','
               <<bottom-top<<','<<right-left<<'\n';
            if(top-1080*yhi<0||bottom-1080*ylo>1080||left+1080*xlo<0||right+1080*xhi>1920)++count;
        }
    }
    std::cout<<"outside viewport "<<count<<'\n';
    if(!out)return 1;
    return count>0;
}
