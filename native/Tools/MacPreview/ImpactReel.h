// Included by makeReel, never called by a pilot or the normal input loop.
using namespace air;
const Quat fieldAxis=Quat::euler(8*rad,0,0);
const auto field=[&](double x,double y,double z) {
    return Vec3{225.,222.,18.}+fieldAxis.rotate({x,y,z});
};
static const auto frameFrom=[](Camera& c,Vec3 aim,Vec3 from,double fov){
    c.pos=from;
    const Vec3 d=aim-from;
    c.rot=Quat::euler(std::atan2(d.y,d.x),std::atan2(d.z,std::hypot(d.x,d.y)),0.);
    c.pilot=c.rear=false;
    c.offsetX=c.offsetY=c.zoom=c.pulseX=c.pulseY=0.;
    c.vfov=fov;
};
const auto begin=[&](int kind,Vec3 pos,Quat rot,Vec3 speed,int secondary=0){
    observe={};caption="驾驶视角";
    host.OpenHangar();
    host.Pick(Pick::Aircraft,kind);
    host.Pick(Pick::Course,2);
    host.Pick(Pick::Preset,0);
    auto& options=host.Pilot.opt;
    options.enemyFire=false;options.quality=2;options.effects=true;
    options.primary[0]=1;options.primary[1]=1;
    options.secondary[kind]=secondary;
    host.Activate(Hot::Launch);
    sim.ord.invulnerable=0.;
    sim.jet.reset(pos,rot,0.);
    sim.jet.vel=speed;
    sim.agl=pos.z-sim.terrain.floor(pos.x,pos.y);
    check(host.Page==Page::Fly&&sim.alive(),"failed to start showcase flight");
};
auto fixed=[&](const char* title,Vec3 p,Vec3 offset,double fov) {
    caption=title;
    observe=[=](Camera& eye){frameFrom(eye,p,p+offset,fov);};
};
auto along=[&](const char* title,double d) {
    caption=title;
    observe=[&,d](Camera& eye) {
        Vec3 pos=eye.bodyPos;
        Vec3 direction=eye.bodyRot.forward();
        if(!sim.ord.shots.empty()){
            const Shot& projectile=sim.ord.shots.front();
            pos=mix(projectile.prev,projectile.pos,host.Fraction);
            direction=projectile.dir;
        }
        const Vec3 side=cross(Vec3{0,0,1},direction).unit();
        check(!sim.ord.shots.empty(),"shot ended during observer segment");
        const double follow=sim.ord.shots.front().weapon==Weapon::JetRadar?.34:.17;
        frameFrom(eye,pos-direction*(d*follow),pos+(side-direction*.60+Vec3{0,0,.165})*d,43.);
        double x=0,y=0;
        check(eye.project(pos,width,height,x,y)&&x>0&&x<width&&y>0&&y<height,"projectile outside observer frame");
    };
};
const auto fly=[](Quat rot,double speed){return rot.forward()*speed;};
const auto runIn=Quat::euler(.13,-.11,.18);
begin(0,field(-292.,0,143.),runIn,fly(runIn,94.));
caption="F-45A    30 mm 机炮";
observe=[&](Camera& eye){
    const double pan=sim.ord.time;
    const Vec3 p=eye.bodyPos;
    frameFrom(eye,p,p+eye.bodyRot.rotate({5.5-pan*3.4,-14.-pan*.8,4.7+.21*pan}),42.);
};
for(int f=0;f<185;++f){
    hold(1,(f>=28&&f<67)||(f>=108&&f<152));
    if(f==90){observe={};caption="座舱连射";press('C');}
    save(f==31?"01-Cannon":f==63?"02-Muzzle":f==121?"03-Cockpit":"");
    check(sim.alive(),"jet firing pass");
}
const auto strafe=Quat::euler(8.*rad,-.43,.075);
begin(0,field(-248,0,66),strafe,{});
fixed("跑道弹着    30 mm 机炮",{118.,206.7,18.85},{7.,-12.,3.3},42.);
for(int f=0;f<120;++f){
    hold(1,f<53);save(f==19?"04-Flecks":f==63?"05-Scuff":f==108?"06-Residue":"");
}
begin(2,field(-248,0,66),strafe,{});
fixed("反载具火箭弹    跑道爆点",{116.,207.,20.8},{11.,-19.,6.1},43.);
for(int f=0;f<148;++f){
    hold(1,f<41);save(f==24?"07-Hot":f==56?"08-Rocket":f==111?"09-Soot":"");
}
begin(1,{-760.,-669.,48.},Quat::euler(.16,-.49,0.),{});
fixed("小鸟    20 mm 机炮入水",{-675.,-655.,.82},{6.,-10.,3.3},39.);
for(int f=0;f<129;++f){
    hold(1,f<63);save(f==35?"10-Water":f==72?"11-Spray":f==108?"12-Ripple":"");
}
begin(2,field(-182.,0,155.),runIn,fly(runIn,25.));
for(int f=0;f<220;++f){
    if(f==8)press('2');
    hold(1,f>=29&&f<35);
    if(f==46)along("武直    线控尾焰",3.7);
    if(f==151){observe={};caption="线控引导";press('C');}
    if(f>=59&&f<82)host.Input.move(.8,-.3);
    save(f==34?"13-WireLaunch":f==80?"14-Wire":f==130?"15-WireFlame":f==201?"16-Guide":"");
    if(f>35)check(!sim.ord.shots.empty()&&sim.ord.shots[0].weapon==Weapon::Wire,"wire lost");
}
begin(0,field(-168.,0,165.),runIn,fly(runIn,94.),2);
for(int f=0;f<124;++f){
    if(f==4)press('2');
    hold(1,f>=17&&f<21);
    if(f==29)along("雷达弹    白烟尾迹",10.);
    save(f==23?"17-RadarLaunch":f==50?"18-Radar":f==90?"19-Vapour":"");
    if(f>23&&f<105)check(!sim.ord.shots.empty()&&sim.ord.shots[0].weapon==Weapon::JetRadar,"radar lost");
}
begin(0,field(-215.,210.,20.),fieldAxis,fieldAxis.rotate({29.,5.,0.}));
bool scrape=false;
for(int f=0;f<94;++f){
    save(f==15?"20-Approach":f==23?"21-Scrape":f==48?"22-Carry":"");
    if(sim.ord.hp<100.)scrape=true;
    check(sim.alive(),"scrape should be survivable");
}
check(scrape,"wing did not graze tower");
begin(3,{-760.,-635.,25.},Quat::euler(.07,-.29,0.),{6.,0.,-27.});
for(int f=0;f<112;++f){
    save(f==38?"23-Transport":f==55?"24-Ditch":f==91?"25-WaterFall":"");
}
check(sim.showingCrash()&&sim.contact.event.surface.skin==ContactSkin::Water,"missing water crash");
const auto nose=Quat::euler(98.*rad,0.,0.);
begin(0,field(-208.,65.,20.),nose,fly(nose,106.));
for(int f=0;f<156;++f){
    save(f==53?"26-Tower":f==89?"27-Strike":f==102?"28-Breakup":f==134?"29-Fall":"");
    if(sim.showingCrash())check(host.Record.data.size()==sim.ticks,"replay recorded extra samples");
}
check(sim.showingCrash()&&sim.contact.event.surface.structure(),"missing wall crash");
check(host.Page==Page::Debrief&&!sim.releasing(),"premature or stuck debrief");
for(int f=0;f<42;++f)save(f==14?"30-Debrief":"");
