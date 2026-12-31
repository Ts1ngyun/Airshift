// Developer option --arcade-film. All menu activity, game frames and audio
// are produced by this app using an isolated test pilot and real input tapes.
using Course=air::Arcade;
const auto mixer=host.audio;
std::ofstream cuts(dir/"sequences.csv");
cuts<<"frame,segment,page,mode,tick,launches,dodges,passes,flare_left,hp,observer\n";
auto chapter=[&](const char* name){
    cuts<<number<<','<<name<<','<<int(host.Page)<<','<<sim.opt.course<<','<<sim.ticks<<','
        <<sim.arcade.launched<<','<<sim.arcade.dodges<<','<<sim.arcade.cleared<<','
        <<sim.ord.flareLeft<<','<<sim.ord.hp<<','<<host.ObserverSeat<<'\n';
};
auto clip=[&](int count,const char* name,auto label){
    chapter(name);
    for(int f=0;f<count;++f){
        qaGain=std::min({1.,f*.25,(count-1-f)*.25});
        save(label(f));
    }
    qaGain=1.;
};
auto prepare=[&](int mode,int tier,bool practice=false){
    host.OpenHangar();
    host.Pilot.opt.quality=2;
    host.Pick(Pick::Course,mode);
    host.Pick(Pick::Tier,tier);
    host.Pick(Pick::StingerTime,practice);
    host.Pick(Pick::Aircraft,0);
    host.Showroom={};
};
auto skip=[&](int target){
    host.audio={};
    while(int(sim.ticks)<target&&!sim.finished()){
        if(host.Playing){
            check(host.PlayingTick<host.Playback.data.size(),"Incomplete input track");
            host.ClockStep(host.Playback.data[host.PlayingTick++]);
        }else host.ClockStep({});
    }
    host.MessageUntil=0.;
    host.audio=mixer;
};
auto flyRoute=[&](){
    host.Activate(Hot::Launch);
    host.audio={};
    air::exercise::CheckFlight inputRoute;
    for(int k=0;k<48000&&!sim.finished();++k)host.ClockStep(inputRoute.sample(sim));
    check(sim.arcade.won()&&host.SaveTape(),"Route did not finish");
    chapter("route-complete");
    host.PlayTape();
    check(host.Playing,"Replay failed");
    host.MessageUntil=0.;
    host.audio=mixer;
};
prepare(Course::swarm,1,true);
clip(170,"hangar",[&](int f){
    if(f==23)host.Showroom.drag(550,390,1.,host.UISeconds,true);
    if(f>=24&&f<101){
        const double a=air::smooth(23.,100.,double(f));
        host.Showroom.drag(550+int(82*a),390+int(26*a),1.,host.UISeconds,false);
    }
    if(f==101)host.Showroom.held=false;
    if(f==111)press('E');
    return f==39?"01-Hangar":f==154?"02-Extreme":"";
});
check(host.Pilot.opt.challengeTier==2&&host.Pilot.opt.stingerFree,"Tier selector");
host.Activate(Hot::Launch);
skip(526);
clip(344,"survival",[&](int f){
    return f==88?"03-Acquisition":f==165?"04-Incoming":f==316?"05-Report":"";
});
check(host.Page==Page::Debrief&&sim.arcade.launched>=4&&!sim.arcade.won(),"No survival report");
host.Activate(Hot::Replay,2);
check(host.Playing&&host.ObserverSeat==2,"No range camera");
host.ObserverSeat=3;
skip(580);
clip(128,"operator",[&](int f){return f==89?"06-Launch":"";});
host.PlayTape();host.ObserverSeat=2;
skip(642);
clip(153,"runway",[&](int f){return f==116?"07-Site":"";});
check(host.Playing&&sim.arcade.launched>=4,"Ground replay lost releases");
host.StartRound();
skip(578);
clip(264,"evasion",[&](int f){
    if(f==12)press('C');
    if(f==139)press('X');
    if(f==164)check(sim.ord.flareLeft>4.&&sim.ord.alerts.empty(),"Flare did not clear the ring");
    if(f==184)press('C');
    return f==130?"08-Cockpit":f==158?"09-Clear":f==198?"10-Countermeasures":"";
});
prepare(Course::coast,1);
clip(72,"coast",[&](int f){return f==45?"11-Race":"";});
flyRoute();
skip(144);
clip(256,"slalom",[&](int f){return f==77?"12-Centre":f==180?"13-Channel":"";});
check(sim.arcade.cleared>0,"Coast crossing missing");
prepare(Course::blockade,1);
clip(76,"blockade",[&](int f){return f==53?"14-Crossfire":"";});
flyRoute();
skip(564);
clip(289,"flak",[&](int f){return f==124?"15-Flak":f==242?"16-Gate":"";});
check(sim.arcade.gunShots>0&&!sim.arcade.launched&&sim.arcade.cleared>=1,"Gun-only airfield missing");
skip(int(host.Playback.data.size())-304);
clip(280,"finish",[&](int f){return f==87?"17-Final":f==234?"18-Result":"";});
check(host.Page==Page::ReplayDone&&sim.arcade.won(),"Missing victory report");
chapter("end");
