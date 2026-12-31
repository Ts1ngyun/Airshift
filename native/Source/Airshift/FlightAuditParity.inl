// Development-only replay of the existing 120 Hz audit stream. No expected
// values, aircraft tuning or case-specific corrections are compiled in here.
// Run after ordinary Game.load and Pilot.load, on a copy of the loaded jet.
#if !UE_BUILD_SHIPPING
namespace {
bool AirshiftAuditTrajectory(const FAirshiftRun& Run){
    const auto Base=Run.Home.parent_path();
    std::ifstream Steps(Base/"commands.txt"),Presets(Base/"options.txt");
    std::ofstream Out(Run.Home/"parity.csv"),Choices(Run.Home/"choices.csv");
    if(!Steps||!Presets||!Out||!Choices)return false;
    Steps.imbue(std::locale::classic()); Out.imbue(std::locale::classic());
    Out<<"id,t,x,y,z,vx,vy,vz,nx,ny,nz,ux,uy,uz,blend,throttle,heat,boost,rpm,pitchrate,rollrate,yawrate,cool\n"
       <<std::setprecision(17);
    Choices<<"id,preset,model,recorded,bodyAim,keyMouse,scoutKeyRoll,zoomTap,cruise16\n";
    auto Plane=Run.Game.jet;
    std::string Label,Previous,Preset;
    int Model=0,LastModel=-1,Step=0,Next=0,Count=0,Series=0;
    double Alt=0,Yaw=0,Pitch=0,Roll=0,VX=0,VY=0,VZ=0;
    air::JetInput U;
    while(Steps>>Label){
        if(!(Steps>>Model>>Step>>Alt>>Yaw>>Pitch>>Roll>>VX>>VY>>VZ
             >>U.pitch>>U.yaw>>U.roll>>U.throttle>>U.mode>>U.boost>>U.brake>>U.balance))return false;
        if(Model<0||Model>=4||Step<0||Label.size()>32||Label.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")!=std::string::npos||
           !std::isfinite(Alt+Yaw+Pitch+Roll+VX+VY+VZ+U.pitch+U.yaw+U.roll+U.throttle))return false;
        if(!Step){
            if(!(Presets>>Preset))return false;
            auto Profile=Run.Pilot;
            Profile.opt.aircraft=Model;
            Profile.opt.normalize();
            air::Settings Menu;
            const auto Tabs=Menu.tabs(Profile);
            const auto Tab=std::find(Tabs.begin(),Tabs.end(),"飞行");
            if(Tab==Tabs.end())return false;
            Menu.tab=int(Tab-Tabs.begin());
            const auto Advance=[&](const std::string& Key){
                const auto Rows=Menu.rows(Profile);
                for(size_t I=0;I<Rows.size();++I)if(Rows[I].name==Key){
                    Menu.row=int(I);Menu.adjust(Profile,1);return true;
                }
                return false;
            };
            // legacy.cjs:69 also switches off keyMouse for the classic case.
            if(Preset=="classic"){
                if(!Advance("飞行手感")||!Advance("键鼠协同"))return false;
            }else if(Preset=="v214"){
                if(!Advance("固定翼巡航"))return false;
            }else if(Preset!="kiana")return false;
            Plane.cfg=Profile.opt.craft[Model];
            const auto& C=Plane.cfg;
            Choices<<Label<<','<<Preset<<','<<C.aircraft<<','<<C.recorded<<','<<C.bodyAim<<','<<C.keyMouse
                   <<','<<C.scoutKeyRoll<<','<<C.zoomTap<<','<<C.cruise16<<'\n';
            Plane.reset({0,0,Alt},air::Quat::euler(Yaw*air::rad,Pitch*air::rad,Roll*air::rad));
            Plane.vel={VX,VY,VZ};
            Previous=Label;LastModel=Model;Next=0;++Series;
        }
        if(Label!=Previous||Model!=LastModel||Step!=Next)return false;
        Plane.step(U,Plane.pos.z);
        const auto N=Plane.rot.forward(),A=Plane.rot.up();
        Out<<Label<<','<<++Next<<','<<Plane.pos.x<<','<<Plane.pos.y<<','<<Plane.pos.z
           <<','<<Plane.vel.x<<','<<Plane.vel.y<<','<<Plane.vel.z<<','<<N.x<<','<<N.y<<','<<N.z<<','<<A.x<<','<<A.y<<','<<A.z
           <<','<<Plane.blend<<','<<Plane.throttle<<','<<Plane.heat<<','<<Plane.boost<<','<<Plane.rpm
           <<','<<Plane.pitchRate<<','<<Plane.rollRate<<','<<Plane.yawRate<<','<<Plane.cool<<'\n';
        ++Count;
    }
    Out.close();Choices.close();
    if(Count==0||!Steps.eof()||!Out||!Choices||(Presets>>Preset)||!Presets.eof())return false;
    UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_PARITY series=%d ticks=%d"),Series,Count);
    return true;
}
}
#endif
