// Ground input path. The Command storage is shared with the tape codec.
// Only the wheel, drive, brake and gunner optic channels are valid here.
namespace aa_input {
Keys initial(){
    Keys k{};
    const int codes[]{'W','S','A','D',32,'C',2,'Z','1','2','3',1,4,'G','M',8,'P','H'};
    static_assert(std::size(codes)==gunnerActions.size());
    for(size_t i=0;i<gunnerActions.size();++i)k[size_t(gunnerActions[i])][0]=codes[i];
    k[size_t(Act::Mark)][1]='T';
    k[size_t(Act::Zoom)][1]='L';
    return k;
}
bool valid(const Keys& k){
    std::bitset<256> used;
    for(size_t i=0;i<k.size();++i){
        if(!gunnerAction(Act(i))){
            if(k[i][0]||k[i][1])return false;
            continue;
        }
        if(!k[i][0])return false;
        for(int code:k[i])if(code){
            if(!validKey(code)||used[code])return false;
            used.set(code);
        }
    }
    return true;
}
void writeMap(std::ostream& out,const Keys& keys){
    for(auto a:gunnerActions)for(int n:keys[size_t(a)])out<<' '<<n;
}
bool readMap(std::istream& in,Keys& keys){
    Keys next{};
    for(auto a:gunnerActions)for(int& n:next[size_t(a)])if(!(in>>n))return false;
    if(!valid(next))return false;
    keys=next;return true;
}
}
Command Pilot::groundInput(const RawInput& r,const std::bitset<256>& state,double dx,double dy){
    Command c;
    const auto down=[&](Act action){return active(gunnerKeys,0,action,state);};
    auto& truck=c.flight;
    truck.throttle=down(Act::More)-down(Act::Less);
    truck.yaw=down(Act::Right)-down(Act::Left);
    truck.brake=down(Act::Power);
    truck.dx=dx;truck.dy=dy;
    truck.view=down(Act::Seat);truck.zoom=down(Act::Zoom);truck.mode=down(Act::Mode);
    c.select=down(Act::Primary)?1:down(Act::Secondary)?2:down(Act::Toggle)?3:0;
    c.fire=down(Act::Shoot);c.repair=down(Act::Repair);
    c.mark=down(Act::Mark);c.map=down(Act::Map);
    if(!r.connected||!opt.training.padLayout){detachPad();return c;}
    if(lastLayout!=opt.training.padLayout||lastDevice!=r.device||lastAircraft!=4||lastDeadzone!=opt.training.deadzone)detachPad();
    lastLayout=opt.training.padLayout;lastDevice=r.device;lastAircraft=4;lastDeadzone=opt.training.deadzone;
    const double d=std::clamp(opt.training.deadzone,0,40)*.01;
    const bool swapped=opt.training.padLayout==2,pedals=opt.training.padLayout==3;
    const double steering=dead(swapped?r.rx:r.lx,d),throttle=dead(pedals?r.rt-r.lt:swapped?r.ry:r.ly,d);
    const double pan=dead(swapped?r.lx:r.rx,d),tilt=dead(swapped?r.ly:r.ry,d);
    auto pressed=[&](unsigned mask){return ((r.pad|r.padPressed)&mask)!=0;};
    const bool seat=pressed(swapped?0x40:0x80),mode=pressed(0x2000);
    if(!armed){
        armed=!(steering||throttle||pan||tilt||seat||mode||r.lt>.4||r.rt>.4);
        return c;
    }
    if(!down(Act::More)&&!down(Act::Less))truck.throttle=throttle;
    if(!down(Act::Left)&&!down(Act::Right))truck.yaw=steering;
    // Convert the turret stick to optical counts, never aircraft roll/pitch.
    truck.dx+=pan*(120.*dt/.108);truck.dy-=tilt*(90.*dt/.108);
    truck.brake|=pressed(swapped?0x80:0x40);
    truck.view|=seat&&!seatDown;truck.mode|=mode&&!modeDown;
    seatDown=seat;modeDown=mode;
    truck.zoom|=pressed(0x100)||(!pedals&&r.lt>.45);
    c.fire|=pressed(0x200)||(!pedals&&r.rt>.45);
    c.repair|=pressed(0x8000);c.mark|=pressed(4);c.map|=pressed(8);
    if(pressed(1))c.select=1;else if(pressed(2))c.select=2;
    return c;
}
