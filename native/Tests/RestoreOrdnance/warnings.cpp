// Same event inputs as warnings.mjs. No expected values are available here.
#include "WarningView.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
using namespace air;
int main(int argc,char** argv){
    if(argc!=2)return 1;
    WarningView w;
    if(!w.load(argv[1]))return 2;
    std::ifstream source("stimuli.txt");
    std::ofstream out("native.csv");
    out<<std::setprecision(17);
    char tag;
    while(source>>tag){
        out<<tag;
        if(tag=='R'){
            double width,height,elapsed;
            bool enhanced,armed;
            AlertListener ear;
            int count;
            source>>width>>height>>elapsed>>enhanced>>armed>>ear.yaw>>ear.look>>ear.rear>>count;
            if(!source||count<1||count>128)return 3;
            std::vector<Alert> alerts;
            for(int n=0;n<count;++n){
                Alert a;
                int phase;
                source>>phase>>a.pos.x>>a.pos.y>>a.pos.z>>a.source>>a.wave>>a.member>>a.progress;
                a.stage=static_cast<AlertStage>(phase);
                alerts.push_back(a);
            }
            const auto result=w.layout(alerts,ear,{},width,height,enhanced,armed,false,elapsed);
            out<<','<<result.width<<','<<result.height<<','<<result.left<<','<<result.top<<','<<result.slots.size();
            for(const auto& a:result.slots){
                const auto p=alerts[a.index].pos;
                out<<','<<a.index<<','<<a.angle<<','<<a.bearing<<','<<a.radius<<','<<a.size
                   <<','<<a.color<<','<<ear.pan(p)<<','<<int(w.sound(alerts[a.index].stage));
            }
        }else if(tag=='G'){
            bool linked,alive,shield,on;
            Vec3 eye;
            source>>linked>>alive>>shield>>on>>eye.x>>eye.y>>eye.z;
            out<<','<<w.glint({},{1,0,0},eye,linked,alive,shield,on);
        }else if(tag=='V'){
            Shot s;
            int weapon;
            bool jet,updated;
            source>>jet>>updated>>s.enemy>>s.type>>weapon;
            s.weapon=static_cast<Weapon>(weapon);
            s.owner=jet?Unit::Jet:Unit::Heavy;
            auto v=WarningView::trail(s,updated,&w);
            out<<','<<v.life<<','<<v.width;
        }else return 4;
        if(!source)return 5;
        out<<'\n';
    }
    return source.eof()&&out?0:6;
}
