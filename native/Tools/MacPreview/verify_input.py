"""Run the UE flow/plans scripts through the native Mac controller adapter.

The simulation receives the same virtual keys as the two unattended smoke
tests. This does not exercise Slate, the Windows input driver or the UE RHI.
Requires fresh Objects from Tools/core_check.py. All profiles are disposable.
"""
import argparse
import re
import subprocess
import tempfile
from pathlib import Path
import preview

mac=Path(__file__).resolve().parent
project=mac.parents[1]
src=project/'Source/Airshift'
cli=argparse.ArgumentParser()
cli.add_argument('--build-dir',type=Path,default=project/'Saved/Portable')
args=cli.parse_args()
build=args.build_dir.resolve()
objects=sorted((build/'obj').glob('*.o'))
if not objects:
    cli.error('Run Tools/core_check.py first')
temp=build/'FlowUI'
temp.mkdir(exist_ok=True)
preview.interface(temp)
s=(src/'FlightInputChecks.cpp').read_text()
procedures=s[s.index('    if(Scenario==TEXT("plans"))'):s.index('    if(Scenario==TEXT("cadence"))')]+s[s.index('    Press(1,EKeys::Enter);'):]
procedures=re.sub(r'const std::filesystem::path Root\(\*FPaths::ConvertRelativePathToFull.*?;',r'',procedures)
procedures=re.sub(r'TEXT\(("[^"]*")\)',r'\1',procedures)
vk={'Escape':27,'Enter':13,'Tab':9,'Down':40,'Right':39,'Delete':46,'ThumbMouseButton':5,'ThumbMouseButton2':6,'RightMouseButton':2,'LeftMouseButton':1,'LeftShift':160,'BackSpace':8}
vk.update({'F'+str(i):111+i for i in range(1,13)})
procedures=re.sub(r'EKeys::(\w+)',lambda m:str(ord(m[1])) if len(m[1])==1 else str(vk[m[1]]),procedures)
code=r"""
#define AIRSHIFT_MAC_PLAYER 1
#include "Preview.mm"
using namespace inspection;
using Page=EFlightPage;
static int count=0,errors=0;
void step(FAirshiftRun& R, string Scenario, int Frame, fs::path Root,double lag){
    const double Hz=60;
    auto Check=[&](bool ok, const char* msg){
        if(!ok)std::cerr<<"FAILED "<<Scenario<<" "<<Frame<<" "<<msg<<std::endl;
        count++;errors+=!ok;
    };
    R.InputClock=15.+Frame/Hz;
    auto Press=[&](int at,int key,int duration=1){
       if(Frame==at)R.Input.key(key,true,R.InputClock-lag);
       if(Frame==at+duration)R.Input.key(key,false,R.InputClock-lag);
    };
    if(Scenario=="plans"){
        if(Frame==32||Frame==50)R.scriptName="试飞三";
        if(Frame==34)R.scriptName="微调三";
    }
"""+procedures+r"""
int main(int argc,char** argv){
 @autoreleasepool{
   const fs::path root=argv[1],work=argv[2];
   for(double lag:{.0001,.009,.015}){
    for(string scenario:{"flow","plans"}){
      count=errors=0;
      RangeSession g;
      Pilot p;
      Camera c;
      FWorld world;
      string err;
      if(!p.load(root,{})||!g.load(root,err)){std::cerr<<err;return 1;}
      Options& o=p.opt;
      hangar::firstFlight(o);
      o.readNotice=scenario!="flow";o.limit=0;o.vsync=false;o.quality=0;o.aircraft=0;o.course=2;o.lesson=0;o.hints=true;o.secondary[0]=0;o.showTypes=false;o.effects=true;o.preset=0;o.craft[0].shake=false;o.craft[0].fov=55;hangar::apply(o,0);o.normalize();
      FAirshiftRun r(g,p,c,world);
      r.ViewWidth=1440;r.ViewHeight=900;
      r.Home=work/(scenario+"_"+std::to_string(lag));
      fs::create_directories(r.Home);
      r.Profile=r.Home/"settings.cfg";
      r.StartRound();
      if(!o.readNotice)r.Change(Page::Notice);
      for(int i=0;i<(scenario=="flow"?118:64);i++){
         step(r,scenario,i,root,lag);
         c=g.displayCamera(r.Fraction,900,1440,(r.Playing||r.Demonstrate)?r.ObserverSeat:0);
      }
      std::cout<<"test "<<scenario<<" lag "<<lag<<" checks "<<count<<" errors "<<errors<<"\n";
      if(errors||count!=(scenario=="flow"?39:13))return 2;
    }
   }
   // Replay the same 480-frame isolated practice scenario as the Win64 job.
   RangeSession game;
   Pilot pilot;
   string error;
   if(!pilot.load(root,{})||!game.load(root,error)){std::cerr<<error;return 1;}
   Options& o=pilot.opt;
   hangar::firstFlight(o);
   o.readNotice=true;o.limit=0;o.vsync=false;o.quality=0;o.aircraft=0;o.course=1;o.lesson=0;
   o.hints=true;o.secondary[0]=0;o.showTypes=false;o.effects=true;o.preset=0;
   o.craft[0].shake=false;o.craft[0].fov=55;o.threats=64;o.normalize();
   game.reset(o);
   int seen=0,alerts=0,first=-1,last=-1;
   for(int n=0;n<960&&!game.finished();++n){
      game.step({});
      bool wire=false;
      for(const auto& shot:game.ord.shots)if(shot.enemy&&shot.weapon==Weapon::FootWire)wire=true;
      if(wire){if(!seen)first=n/2;++seen;last=n/2;}
      if(!game.ord.alerts.empty())++alerts;
   }
   std::cout<<"test wire ticks "<<seen<<" first_frame "<<first<<" last_frame "<<last<<" alerts "<<alerts<<std::endl;
   if(!seen||alerts)return 3;
   // Host-level impact lifecycle, including the cut from an in-cockpit
   // recording. Start at the same tower on both sides of the replay.
   for(const int skip:{0,13,27})for(bool replay:{false,true}){
      FWorld w;Camera eye;FAirshiftRun h(game,pilot,eye,w);
      h.Home=work/("contact_"+std::to_string(skip)+"_"+std::to_string(replay));
      fs::create_directories(h.Home);
      h.Profile=h.Home/"settings.cfg";
      o.course=2;hangar::apply(o,0);o.enemyFire=false;o.effects=true;o.normalize();
      h.StartRound();
      if(replay){
         h.Playback.start=o;h.Playback.data.resize(150);
         h.Playing=true;h.PlayingTick=0;
      }
      const Vec3 origin=Vec3{225.,222.,18.}+Quat::euler(8.*rad,0,0).rotate({-208.,203.,20.});
      game.jet.reset(origin,Quat::euler(98.*rad,0,0),106.);
      game.jet.observerSeat(true);game.ord.invulnerable=0.;
      size_t calls=0;
      h.audio=[&](const int16_t*,size_t){++calls;};
      auto press=[&](int key){h.Input.key(key,true);h.Input.key(key,false);};
      int frame=0;
      auto advance=[&](){h.frame(10.+double(++frame)/30.,1./30.,1600,900);};
      while(frame<45&&game.alive())advance();
      if(!game.releasing()||h.Page!=Page::Fly||eye.pilot||calls!=size_t(frame*4))return 4;
      const auto frozen=game.ticks;
      const auto countAtImpact=replay?h.PlayingTick:h.Record.data.size();
      if(frozen!=countAtImpact)return 5;
      if(skip)press(skip);
      advance();
      if(skip&&h.Page==Page::Fly)return 6;
      while(h.Page==Page::Fly&&frame<70)advance();
      if(h.Page!=(replay?Page::ReplayDone:Page::Debrief)||game.ticks!=frozen)return 7;
      if(!skip&&(calls!=frozen+132||game.releaseFrame!=132))return 8;
      if(countAtImpact!=(replay?h.PlayingTick:h.Record.data.size()))return 9;
      press(13);advance();
      if(h.Page!=Page::Fly||!game.alive()||game.showingCrash()||game.releaseFrame||game.contact.event)return 10;
      std::cout<<"PASS tower contact: skip="<<skip<<" replay="<<replay<<" tape="<<frozen<<" calls="<<calls<<"\n";
   }
 }
}
"""
(temp/'Flow.mm').write_text(code)
subprocess.run(['clang++','-std=c++20','-mmacosx-version-min=14.0','-O1','-fobjc-arc','-I'+str(src),'-I'+str(src/'Sim'),'-I'+str(mac),'-I'+str(temp),temp/'Flow.mm',*objects,'-framework','Foundation','-framework','AppKit','-framework','Metal','-framework','MetalKit','-framework','CoreText','-o',temp/'Flow'],check=True)
with tempfile.TemporaryDirectory(dir=temp) as d:
 subprocess.run([temp/'Flow',project/'Content/Flight',d],check=True)
