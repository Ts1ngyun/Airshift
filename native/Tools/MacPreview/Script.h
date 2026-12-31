// Running the app with --exercise writes to a separate temporary profile.
// Inputs go only to this game's RawInput and never to other applications.
struct Exercise {
    static constexpr int total=813;
    static void require(bool ok,const char* msg){check(ok,std::string("host flow: ")+msg);}
    static void frame(Live& state,int n,NSWindow* parent){
        auto& r=state.host;
        auto& input=r.Input;
        auto press=[&](int k){input.key(k,true);input.key(k,false);};
        auto click=[&](inspection::EHot key,int arg,int row){
            for(const auto& hot:r.Hot)if(hot.Action==key&&hot.Arg==arg&&hot.Row==row){
                input.pointerX=int(hot.X+hot.W*.5);input.pointerY=int(hot.Y+hot.H*.5);press(1);return;
            }
            std::cerr<<"frame="<<n<<" page="<<int(r.Page)<<" button="<<int(key)<<" arg="<<arg<<" row="<<row<<" candidates ";
            for(const auto& h:r.Hot)std::cerr<<int(h.Action)<<"/"<<h.Arg<<"/"<<h.Row<<" ";
            std::cerr<<"\n";
            require(false,"hotspot missing");
        };
        using Hit=inspection::EHot;using Pick=air::hangar::Pick;
        using Op=inspection::EPlanClick;
        constexpr auto sens=air::PlanKind::Sensitivity,keys=air::PlanKind::Bindings,body=air::PlanKind::Vehicle;
        auto plan=[&](Op op,int slot=-1){click(Hit::Plan,int(op),slot);};
        const auto bound=[&](air::Act a){
            const auto& keys=r.Pilot.mapping()[size_t(a)];
            const auto code=keys[0]?keys[0]:keys[1];
            require(code>0,"exercise requires mapped input");
            return code;
        };
        const auto drag=[&](Pick field,double t,bool begin){
            for(const auto& h:r.Hot)if(h.Action==Hit::Slider&&h.Arg==int(field)){
                input.pointerX=int(std::round(h.X+h.W*t));input.pointerY=int(h.Y+h.H*.5);
                if(begin)input.key(1,true);
                return;
            }
            require(false,"missing training slider");
        };
        static double initialTravel=0;
        static std::string originalVehicle,originalSens;
        switch(n){
            case 1:require(r.Page==Page::Notice,"disclaimer");press(13);break;
            case 3:require(r.Page==Page::Hangar&&r.Pilot.opt.readNotice,"hangar");click(Hit::Choose,int(Pick::Aircraft),1);break;
            case 5:require(r.Game.opt.aircraft==1,"select scout");press(38);break;
            case 7:require(r.Game.opt.aircraft==0,"select jet");press(51);break;
            case 9:require(r.Pilot.opt.course==4,"school");click(Hit::Choose,int(Pick::Lesson),8);break;
            case 11:require(r.Pilot.opt.lesson==8,"cut");press(113);break;
            case 13:require(r.Page==Page::LessonNotice&&!r.HideLessonNotice,"lesson notice before launch");press(13);break;
            case 15:require(r.Demonstrate&&r.Page==Page::Fly,"start demonstration");press('C');break;
            case 17:require(r.Eye.pilot&&r.ObserverSeat==1&&!r.Game.jet.pilot,"seat copy");press('C');break;
            case 19:require(!r.Eye.pilot,"chase");press(113);break;
            case 21:require(!r.Demonstrate&&r.Game.inLesson(),"take over");press('P');break;
            case 23:require(r.Page==Page::Pause,"pause");click(Hit::Hangar,0,-1);break;
            case 25:require(r.Page==Page::Hangar,"home");press(49);break;
            case 27:click(Hit::Choose,int(Pick::Preset),0);break;
            case 29:require(!r.Pilot.opt.threats&&!r.Pilot.opt.gunsAA,"quiet custom");click(Hit::Tab,0,-1);break;
            case 31:require(r.Page==Page::Settings,"edit");press(9);break;
            case 33:{
                require(r.Menu.tab==1,"threat tab");
                const auto rows=r.Menu.rows(r.Draft);
                const auto row=std::find_if(rows.begin(),rows.end(),[](const auto& x){return x.name=="毒刺";});
                require(row!=rows.end()&&row->note.find("探测 800 m   锁定 450 m   最大行程 1000 m")!=std::string::npos,"Stinger source distances");
                press(27);break;
            }
            case 35:require(r.Page==Page::Hangar,"settings to hangar");press(13);break;
            case 37:require(r.Page==Page::Fly&&!r.Game.inLesson(),"custom launch");input.key('W',true);input.key(1,true);break;
            case 44:input.key('E',true);break;
            case 55:input.key('E',false);input.key(1,false);input.key(160,true);break;
            case 65:{
                const auto& stinger=r.Game.ord.waveSpec(air::Weapon::Stinger);
                const auto& jet=r.Game.ord.spec(air::Weapon::JetAir);
                const auto& surface=r.Game.ord.spec(air::Weapon::Ground);
                require(stinger.lock==450.&&stinger.detect==800.&&stinger.range==1000.&&
                    jet.lock==450.&&jet.range==1000.&&r.Game.opt.aircraft==0&&surface.lock==500.&&surface.detect==600.&&surface.range==1000.,"live range table");
            }require(r.Game.ord.fired>0,"manual shooting");press('C');break;
            case 69:require(r.Eye.pilot,"cockpit");input.key('V',true);break;
            case 78:input.key('V',false);input.key(160,false);input.key('W',false);break;
            case 83:press('C');break;
            case 85:require(!r.Eye.pilot,"leave cockpit");press('X');break;
            case 89:require(r.Game.ord.flareLeft>0&&r.Game.ord.alerts.empty(),"flare");input.key('M',true);break;
            case 91:require(r.Game.mapOpen,"map");input.key('M',false);break;
            case 94:press(117);break;
            case 97:press(118);break;
            case 99:require(r.Playing,"replay");press(116);break;
            case 104:require(!r.Playing,"leave replay");press(27);break;
            case 106:require(r.Page==Page::Settings,"in-flight edit");press(8);break;
            case 108:require(r.Page==Page::Fly,"discard edit");press(112);break;
            case 110:require(r.Page==Page::Guide,"guide");press(13);break;
            case 112:require(r.Page==Page::Fly,"guide return");press('P');break;
            case 115:click(Hit::Hangar,0,-1);break;
            case 117:press(50);break;
            case 119:press(13);break;
            case 122:require(r.Game.duel()&&r.Page==Page::Fly,"duel launch");break;
            case 124:press(27);break;
            case 126:require(r.Page==Page::Settings,"duel draft");click(Hit::Tab,7,-1);break;
            case 128:
                require(r.Menu.tab==7&&!r.Menu.meter.tag.empty(),"response preview available");
                originalVehicle=r.Draft.exportPlan(body);originalSens=r.Draft.exportPlan(sens);
                initialTravel=r.Menu.meter.vertical[0].pitch;
                click(Hit::Adjust,1,2);break;
            case 130:
                require(std::abs(r.Menu.meter.vertical[0].pitch)>std::abs(initialTravel),"mouse travel refresh");
                require(r.Draft.activePlan(sens)==-1&&r.Pilot.exportPlan(sens)==originalSens,"independent preview");
                click(Hit::Tab,8,0);break;
            case 132:
                require(r.Menu.group()==sens&&r.Menu.tab==8,"sensitivity slots");
                r.scriptName="环飞 101";plan(Op::Store,2);break;
            case 134:
                require(r.Draft.plan(sens,2).name=="环飞 101"&&r.Draft.activePlan(sens)==2,"name personal slot");
                r.scriptName="默认";press('N');break;
            case 136:
                require(r.Draft.plan(sens,2).name=="环飞 101"&&!r.Menu.notice.empty(),"reject duplicate title");
                r.scriptName="低空微调";plan(Op::Rename,2);break;
            case 138:
                require(r.Draft.plan(sens,2).name=="低空微调","rename slot");
                plan(Op::Store,0);break;
            case 140:require(r.Menu.confirm==int(Op::Store),"protect default");press(27);break;
            case 142:require(!r.Menu.confirm&&r.Draft.activePlan(sens)==2,"cancel overwrite");plan(Op::Apply,0);break;
            case 144:require(r.Draft.activePlan(sens)==0,"apply factory");plan(Op::Apply,2);break;
            case 146:require(r.Draft.activePlan(sens)==2,"restore personal");plan(Op::Shelf,1);break;
            case 148:require(r.Menu.group()==keys,"binding shelf");plan(Op::Apply,1);break;
            case 150:require(r.Draft.activePlan(keys)==1&&r.Draft.activePlan(sens)==2,"author binds only");press(40);break;
            case 152:require(r.Menu.planSlot==2,"navigate blank slot");r.scriptName="侧键";press('S');break;
            case 154:require(r.Draft.plan(keys,2).name=="侧键"&&r.Draft.activePlan(keys)==2,"copy author");press(39);break;
            case 156:
                require(r.Menu.group()==body&&r.Draft.plan(body,0).ready()&&!r.Draft.plan(body,1).ready(),"only DF supplied");
                r.scriptName="暂存";plan(Op::Store,3);break;
            case 158:require(r.Draft.activePlan(body)==3,"DF clone");press(46);break;
            case 160:require(r.Menu.confirm==int(Op::Restore),"clear requires confirmation");plan(Op::No);break;
            case 162:require(!r.Menu.confirm&&r.Draft.plan(body,3).ready(),"keep body slot");press(46);break;
            case 164:plan(Op::Yes);break;
            case 166:require(!r.Draft.plan(body,3).ready()&&r.Draft.exportPlan(body)==originalVehicle,"clear only chosen slot");press(37);break;
            case 168:require(r.Menu.group()==keys&&r.Menu.planSlot==2,"back to active binding slot");press('S');break;
            case 170:require(r.Menu.confirm==int(Op::Store),"overwrite confirmation");press(13);break;
            case 172:require(!r.Menu.confirm&&r.Draft.activePlan(keys)==2,"accept overwrite");press(27);break;
            case 174:{
                require(r.Page==Page::Fly&&r.Pilot.activePlan(sens)==2&&r.Pilot.activePlan(keys)==2,"commit grouped edits");
                air::Pilot read;
                require(read.load(state.video.content/"Flight",r.Profile)&&read.activePlan(sens)==2&&read.activePlan(keys)==2
                    &&read.plan(sens,2).name=="低空微调"&&read.plan(keys,2).name=="侧键"&&read.exportPlan(body)==originalVehicle,
                    "profile re-open");
                press(27);break;}
            case 176:click(Hit::Tab,8,-1);break;
            case 178:plan(Op::Shelf,0);break;
            case 180:plan(Op::Apply,1);break;
            case 182:require(r.Draft.activePlan(sens)==1,"author sensitivity");plan(Op::Store,0);break;
            case 184:plan(Op::Yes);break;
            case 186:require(r.Draft.plan(sens,0).data==r.Draft.plan(sens,1).data,"overwrite");plan(Op::Restore,0);break;
            case 188:press(13);break;
            case 190:require(r.Draft.plan(sens,0).data!=r.Draft.plan(sens,1).data,"recover factory");press(8);break;
            case 192:require(r.Page==Page::Fly&&r.Pilot.activePlan(sens)==2,"discard changes");press(27);break;
            case 194:click(Hit::Tab,4,-1);break;
            case 196:click(Hit::Tab,8,1);break;
            case 198:require(r.Menu.group()==keys,"shortcut keys");click(Hit::Tab,2,-1);break;
            case 200:click(Hit::Tab,8,2);break;
            case 202:require(r.Menu.group()==body,"shortcut vehicle");press(8);break;
            case 204:require(r.Page==Page::Fly&&r.Game.duel(),"continue flight after edit");break;
            case 206:press(27);break;
            case 208:click(Hit::Tab,7,-1);break;
            case 210:require(!r.Menu.probeAlternate&&r.Menu.probeCounts==120&&r.Menu.meter.vertical[3].peak>0,"shoulder preview");
                initialTravel=r.Menu.meter.vertical[0].pitch;click(Hit::ProbeMode,0,-1);break;
            case 212:require(r.Menu.probeAlternate&&!r.Game.jet.vertical&&std::abs(initialTravel-r.Menu.meter.vertical[0].pitch)>.01,"hover preview only");press('Z');break;
            case 214:require(!r.Menu.probeAlternate,"restore preview");press('T');break;
            case 216:require(r.Menu.probeCounts==360&&r.Menu.meter.vertical[0].pitch>initialTravel,"quick swipe");click(Hit::ProbeCounts,0,-1);break;
            case 218:require(r.Menu.probeCounts==60&&r.Menu.meter.vertical[0].pitch<initialTravel,"small swipe");press('T');break;
            case 220:require(r.Menu.probeCounts==120,"restore count");press(27);break;
            case 222:require(!r.Game.jet.vertical&&r.Page==Page::Fly&&r.Pilot.activePlan(sens)==2,"preview leaves gameplay unchanged");break;
            case 224:press(27);break;
            case 226:click(Hit::Tab,8,-1);break;
            case 228:plan(Op::Shelf,0);break;
            case 230:r.scriptName="临时读写测试";plan(Op::Store,3);break;
            case 232:
                r.Profile=r.Home/"settings.cfg"/"invalid.cfg";press(27);break;
            case 234:require(r.Page==Page::Settings&&r.Menu.saveFailed&&r.Draft.plan(sens,3).ready()&&
                    !r.Pilot.plan(sens,3).ready(),"save failure kept draft and previous slots");
                r.Profile=r.Home/"settings.cfg";press(27);break;
            case 236:require(r.Page==Page::Fly&&r.Pilot.activePlan(sens)==3,"retry draft write");break;
            case 238:press('P');break;
            case 240:click(Hit::Hangar,0,-1);break;
            case 242:press('4');break;
            case 244:
                require(r.Pilot.opt.course==5,"new challenge tab");
                input.pointerX=r.ViewWidth/2;input.pointerY=r.ViewHeight*2/5;
                input.key(1,true);break;
            case 246:input.pointerX+=154;input.pointerY+=5;break;
            case 247:require(r.Showroom.held&&r.Showroom.yaw>.3,"turn aircraft");input.key(1,false);input.wheel=1;break;
            case 248:require(!r.Showroom.held&&r.Showroom.scale<1.,"zoom aircraft");press(2);break;
            case 249:require(r.Showroom.yaw==0.&&r.Showroom.scale==1.,"orbit reset");press('T');break;
            case 250:require(r.Pilot.opt.stingerFree,"unlimited from T");click(Hit::Choose,int(Pick::StingerTime),0);break;
            case 251:require(!r.Pilot.opt.stingerFree,"timed from click");click(Hit::Tab,0,-1);break;
            case 252:click(Hit::Tab,1,-1);break;
            case 253:click(Hit::Slider,0,3);break;
            case 254:require(r.Draft.opt.wavePace>=114&&r.Draft.opt.wavePace<=116,"live pace slider");press(8);break;
            case 256:require(r.Pilot.opt.wavePace==100,"discard slider changes");press('Q');break;
            case 257:require(r.Pilot.opt.challengeTier==0,"easy tier");press('E');break;
            case 258:require(r.Pilot.opt.challengeTier==1,"standard tier");click(Hit::Choose,int(Pick::Aircraft),0);break;
            case 260:press(13);break;
            case 262:{
                require(r.Page==Page::Fly&&r.Game.arcade.mode==5&&r.Game.traffic.targets.size()==24,"stinger roster");
                while(r.Game.ticks<580)r.ClockStep({});
                require(r.Game.ord.alerts.empty(),"entry grace");
                while(r.Game.ticks<843&&!r.Game.finished())r.ClockStep({});
                require(r.Game.arcade.launched>0&&!r.Game.ord.alerts.empty(),"rolling fire");
                press('X');break;
            }
            case 264:require(r.Game.ord.flareLeft>0&&r.Game.ord.alerts.empty(),"clear warnings");press('P');break;
            case 266:click(Hit::Restart,0,-1);break;
            case 268:
                for(int k=0;k<42&&r.Page==Page::Fly;++k)r.HandleControls(.25);
                break;
            case 270:
                require(r.Page==Page::Debrief&&r.Game.arcade.finish==air::Arcade::Finish::Down,"actual loss screen");
                click(Hit::Replay,2,-1);break;
            case 272:
                require(r.Playing&&r.ObserverSeat==2&&r.Game.arcade.active(),"open ground replay");
                for(int k=0;k<27;++k)r.HandleControls(.25);
                break;
            case 274:require(r.Game.arcade.launched>0&&!r.Eye.pilot,"range view");press(115);break;
            case 276:require(r.ObserverSeat==3,"replay detail");press('C');break;
            case 278:require(r.Eye.pilot,"replay cockpit");press(115);break;
            case 280:
                require(r.ObserverSeat==2,"F4 cycle");
                for(int k=0;k<25&&r.Page==Page::Fly;++k)r.HandleControls(.25);
                break;
            case 282:require(r.Page==Page::ReplayDone,"tape finished");press(27);break;
            case 284:require(r.Page==Page::Hangar&&r.Pilot.opt.course==5,"loss to hangar");press(39);break;
            case 286:require(r.Pilot.opt.course==6,"coastal gates");press(13);break;
            case 288:{
                air::exercise::CheckFlight checks;
                const auto total=r.Game.arcade.rules.rings;
                const auto limit=unsigned(120*r.Game.arcade.rules.seconds);
                while(r.Game.arcade.cursor<total-1&&!r.Game.finished()&&r.Game.ticks<limit)r.ClockStep(checks.sample(r.Game));
                require(r.Game.arcade.cursor==total-1,"arrived at final leg");
                while(r.Game.arcade.goal()&&r.Game.arcade.goal()->mark(r.Game.jet.pos)<-2.7&&
                      !r.Game.finished()&&r.Game.ticks<limit)r.ClockStep(checks.sample(r.Game));
                break;
            }
            case 292:{
                require(r.Page==Page::Debrief&&r.Game.arcade.won()&&r.Book.improved,"completed gates");
                air::FlightBook stored;
                require(stored.read(r.Home/"challenge.scores")&&stored.best(6,1,0).points==r.Game.arcade.points,
                        "persistent best");
                press(116);break;
            }
            case 294:
                require(r.Playing&&r.Game.arcade.mode==6,"play best lap");
                for(int k=0;k<490&&r.Page==Page::Fly;++k)r.HandleControls(.25);
                break;
            case 296:require(r.Page==Page::ReplayDone&&r.Game.arcade.won()&&
                r.Book.best(6,1,0).points==r.Game.arcade.points,"same replay score");press(27);break;
            case 298:click(Hit::Choose,int(Pick::Course),7);break;
            case 300:require(r.Pilot.opt.course==7,"blockade");press(13);break;
            case 302:
                require(r.Game.traffic.targets.size()==2,"AA pair");
                while(r.Game.ticks<850&&!r.Game.finished())r.ClockStep({});
                break;
            case 304:require(r.Game.arcade.gunShots>0&&r.Game.arcade.launched==0&&r.Game.ord.alerts.empty(),"gun-only AA");press('P');break;
            case 306:click(Hit::Hangar,0,-1);break;
            case 308:press(37);break;
            case 310:press(37);break;
            case 312:press('T');break;
            case 314:press(13);break;
            case 316:require(r.Game.arcade.unlimited,"unlimited start");press('P');break;
            case 318:click(Hit::Hangar,0,-1);break;
            case 321:require(r.Page==Page::Hangar,"back to hangar");break;
            // Native input path for all dedicated exercises. No saved user data.
            case 322:click(Hit::Choose,int(Pick::Course),8);break;
            case 324:
                require(r.Page==Page::Hangar&&r.Pilot.opt.course==8,"specialist tab");
                click(Hit::Choose,int(Pick::Moving),1);break;
            case 326:
                require(r.Pilot.opt.training.moving,"moving ground target");
                drag(Pick::Speed,.24,true);break;
            case 327:
                require(r.Pilot.opt.training.speed>=23&&r.Pilot.opt.training.speed<=25,"speed slider start");
                drag(Pick::Speed,.8,false);break;
            case 328:input.key(1,false);break;
            case 330:
                require(r.Pilot.opt.training.speed==69&&!r.Showroom.held,"speed drag not aircraft orbit");
                drag(Pick::Accuracy,.55,true);break;
            case 331:drag(Pick::Accuracy,.81,false);break;
            case 332:input.key(1,false);break;
            case 334:
                require(r.Pilot.opt.training.accuracy==81,"AA precision");
                click(Hit::Choose,int(Pick::ReturnFire),0);break;
            case 336:
                require(!r.Pilot.opt.training.returnFire,"disable target shooting");
                click(Hit::Choose,int(Pick::Target),3);break;
            case 338:
                require(r.Pilot.opt.training.target==3,"select light tank");
                click(Hit::Choose,int(Pick::Target),5);break;
            case 340:click(Hit::Choose,int(Pick::Aircraft),2);break;
            case 342:click(Hit::Choose,int(Pick::Alt),(r.Pilot.opt.secondary[2]+1)%3);break;
            case 344:if(r.Pilot.opt.secondary[2]!=2)click(Hit::Choose,int(Pick::Alt),(r.Pilot.opt.secondary[2]+1)%3);break;
            case 346:if(r.Pilot.opt.secondary[2]!=2)click(Hit::Choose,int(Pick::Alt),2);break;
            case 348:
                require(air::loadout(r.Pilot.opt,true)==air::Weapon::Ground,"3rd mount AH");
                press(13);break;
            case 350:
                require(r.Game.drill.strike()&&r.Game.drill.target==air::Unit::Light&&
                        std::abs(r.Game.traffic.targets.front().vel.length()*3.6-69.)<.1,"live moving target");
                press(bound(air::Act::Secondary));break;
            case 352:
                require(r.Game.selected()==air::Weapon::Ground&&r.Game.ord.spec(air::Weapon::Ground).lock==380.,"attack AGM");
                press(112);break;
            case 354:require(r.Page==Page::Guide,"strike guide");press(13);break;
            case 356:press('P');break;
            case 358:click(Hit::Hangar,0,-1);break;
            case 360:click(Hit::Choose,int(Pick::Course),9);break;
            case 362:
                require(r.Pilot.opt.course==9&&r.Pilot.opt.aircraft==2,"delivery selection");
                press(38);break;
            case 364:
                require(r.Pilot.opt.aircraft==0,"delivery skips scout");
                press(40);break;
            case 366:
                require(r.Pilot.opt.aircraft==2,"delivery skips transport");
                click(Hit::Choose,int(Pick::Location),2);break;
            case 368:click(Hit::Choose,int(Pick::Manual),1);break;
            case 370:click(Hit::Choose,int(Pick::Target),1);break;
            case 372:press(13);break;
            case 374:{
                require(r.Game.drill.delivery()&&r.Game.terrain.variant()==2&&!r.Game.drill.called&&
                        r.Game.jet.pos.z<r.Game.drill.pad.z&&r.Game.traffic.targets.empty(),"standby below cliff");
                press(bound(air::Act::Mark));break;
            }
            case 376:
                require(r.Game.drill.suspended()&&r.Game.traffic.targets.size()==1,"call once by mark");
                press(112);break;
            case 378:require(r.Page==Page::Guide,"drop guide");press(13);break;
            case 380:
                while(!r.Game.finished()&&r.Game.drill.cargoTime<10.46&&r.Game.ticks<1600)r.ClockStep({});
                require(r.Game.drill.braking>.9&&r.Game.drill.suspended(),"reverse thrust live");break;
            case 382:
                for(int i=0;i<10&&r.Page==Page::Fly;++i)r.HandleControls(.25);
                break;
            case 384:
                require(r.Page==Page::Debrief&&r.Game.drill.result==air::Drills::Result::Touchdown,"tank touchdown");
                press(116);break;
            case 386:
                require(r.Playing&&r.Game.drill.delivery(),"cargo replay");
                for(int i=0;i<75&&r.Page==Page::Fly;++i)r.HandleControls(.25);
                break;
            case 388:require(r.Page==Page::ReplayDone&&r.Game.drill.landed,"same drop deadline");press(27);break;
            case 390:click(Hit::Choose,int(Pick::Location),0);break;
            case 392:click(Hit::Choose,int(Pick::Manual),0);break;
            case 394:click(Hit::Choose,int(Pick::Target),0);break;
            case 396:press(13);break;
            case 398:
                require(r.Game.drill.target==air::Unit::AA&&r.Game.terrain.variant()==1,"cave AA");
                while(!r.Game.finished()&&r.Game.ticks<1760)r.ClockStep({});
                require(r.Game.drill.landed&&!r.Game.finished(),"AA remains vulnerable");
                break;
            case 400:press('P');break;
            case 402:click(Hit::Hangar,0,-1);break;
            case 404:click(Hit::Choose,int(Pick::Course),10);break;
            case 406:
                require(r.Pilot.opt.course==10,"playable AA tab");
                require(r.Pilot.opt.training.gun==1,"AA defaults to 30 mm");
                click(Hit::Choose,int(Pick::MainAA),0);break;
            case 407:require(!r.Pilot.opt.training.gun,"20 mm remains selectable");click(Hit::Choose,int(Pick::MainAA),1);break;
            case 408:click(Hit::Choose,int(Pick::AltAA),1);break;
            case 410:press(112);break;
            case 412:require(r.Page==Page::Guide,"AA guide at hangar");press(13);break;
            case 414:click(Hit::Tab,0,-1);break;
            case 416:
                require(r.Draft.opt.training.missile==1&&r.Draft.opt.training.gun==1,"AA dual slots");
                click(Hit::Tab,7,-1);break;
            case 418:{
                const auto rows=r.Menu.rows(r.Draft);
                const auto key=std::find_if(rows.begin(),rows.end(),[](const auto& x){return x.name=="炮塔灵敏度";});
                require(key!=rows.end(),"gun sensitivity");
                click(Hit::Adjust,1,int(key-rows.begin()));break;
            }
            case 420:
                require(r.Draft.opt.training.sensitivity==r.Pilot.opt.training.sensitivity+1,"gun sensitivity preview");
                press(27);break;
            case 422:require(r.Page==Page::Hangar&&r.Pilot.opt.training.sensitivity==101,"apply gun sensitivity");press(13);break;
            case 424:
                require(r.Game.drill.aa()&&r.Game.terrain.variant()==3&&r.Game.craft()==air::Unit::AA&&
                    r.Game.selected()==air::Weapon::AA30,"AA deployment");
                input.key(bound(air::Act::More),true);
                input.key(bound(air::Act::Zoom),true);input.key(bound(air::Act::Shoot),true);break;
            case 429:input.move(8.,-17.);break;
            case 437:{
                require(!r.Game.drill.aiming&&!r.Eye.pilot&&r.Eye.zoom==0.&&r.Game.ord.fired>0&&r.Game.drill.driveSpeed>0.,"external RMB / shoot / drive");
                input.key(bound(air::Act::Shoot),false);input.key(bound(air::Act::Zoom),false);
                input.key(bound(air::Act::More),false);break;
            }
            case 439:press(bound(air::Act::Seat));break;
            case 441:
                require(r.Game.drill.optics&&r.Eye.pilot,"gunner camera");
                press(bound(air::Act::Secondary));break;
            case 443:
                require(r.Game.selected()==air::Weapon::AARadar,"AA radar ready");
                press(bound(air::Act::Shoot));break;
            case 445:
                require(r.Game.ord.mag(air::Weapon::AARadar).rounds==3&&!r.Game.ord.lockId,"AA radar launch");
                press('P');break;
            case 447:
                require(r.Page==Page::Pause,"AA pause");
                click(Hit::Restart,0,-1);break;
            case 449:
                require(r.Page==Page::Fly&&r.Game.drill.driveSpeed==0.&&!r.Game.drill.optics,"reset AA");
                for(int i=0;i<230&&r.Page==Page::Fly;++i)r.HandleControls(.25);
                break;
            case 451:
                require(r.Page==Page::Debrief&&r.Game.drill.result==air::Drills::Result::Lost,"AA loss page");
                press(116);break;
            case 453:require(r.Playing&&r.Game.drill.aa(),"AA replay");press(bound(air::Act::Seat));break;
            case 455:
                require(r.Eye.pilot&&!r.Game.drill.optics,"switch AA replay seat");
                for(int i=0;i<230&&r.Page==Page::Fly;++i)r.HandleControls(.25);
                break;
            case 457:require(r.Page==Page::ReplayDone&&!r.Game.alive(),"AA replay outcome");press(27);break;
            case 459:{
                air::Pilot restored;
                require(r.Page==Page::Hangar&&restored.load(state.video.content/"Flight",r.Profile)&&
                   restored.opt.training==r.Pilot.opt.training&&restored.opt.course==10,"dedicated options persisted");
                press(49);break;
            }
            case 461:require(r.Pilot.opt.course==2&&r.Game.terrain.variant()==0,"reset island on exit");press('5');break;
            case 463:click(Hit::Choose,int(Pick::Course),10);break;
            case 465:click(Hit::Choose,int(Pick::AAHealth),0);break;
            case 467:click(Hit::Choose,int(Pick::HeavyHealth),0);break;
            case 469:click(Hit::Choose,int(Pick::Evasive),0);break;
            case 471:
                require(!r.Pilot.opt.training.evasive,"straight entry");
                click(Hit::Choose,int(Pick::Evasive),1);break;
            case 473:click(Hit::Choose,int(Pick::LeadMode),2);break;
            case 475:press(13);break;
            case 477:
                require(r.Game.drill.aa()&&r.Game.ord.unlimited&&r.Game.traffic.targets.at(0).unlimited
                     &&r.Game.drill.leadMode==2&&r.Game.drill.evasive,"dual infinite and pro");
                press(bound(air::Act::Mode));break;
            case 479:require(!r.Game.drill.leadMode,"Pro to off");press(bound(air::Act::Mode));break;
            case 481:
                require(r.Game.drill.leadMode==1&&r.Pilot.opt.training.leadMode==2,"local lead switch");
                press(112);break;
            case 483:require(r.Page==Page::Guide,"runtime guide");press(13);break;
            case 485:
                for(int k=0;k<104&&!r.Game.drill.receivedTicks;++k)r.HandleControls(.25);
                require(r.Game.alive()&&r.Game.drill.received>0.,"infinite registers damage");
                press('P');break;
            case 487:require(r.Page==Page::Pause,"sparring pause");press('T');break;
            case 489:require(r.Page==Page::Debrief&&r.Game.alive(),"manual AA report");press(116);break;
            case 491:
                require(r.Playing&&r.Game.drill.aa(),"manual ending replay");
                for(int k=0;k<112&&r.Page==Page::Fly;++k)r.HandleControls(.25);
                break;
            case 493:
                require(r.Page==Page::ReplayDone&&r.Game.drill.received>0.&&r.Game.drill.leadMode==1,
                        "replay includes defense input");press(27);break;
            case 495:require(r.Page==Page::Hangar,"return after replay");press('1');break;
            case 497:press('L');break;
            case 505:
                require([parent.attachedSheet isKindOfClass:ASLiveryWindow.class],"L workshop sheet");
                [parent.attachedSheet performClose:nil];break;
            case 528:
                require(!parent.attachedSheet,"L closed");
                if(!exerciseMap.empty()){
                    fs::create_directories(r.Home/"MapLab");
                    fs::copy_file(exerciseMap,r.Home/"MapLab"/"project.airmap");
                    r.PersonalMap=air_maplab::load(r.Home);
                    require(r.PersonalMap&&!r.PersonalMap->meshes.empty()&&!r.PersonalMap->textures.empty(),"sample reload");
                }
                press('M');break;
            case 554:{
                NSWindow* sheet=parent.attachedSheet;
                require(sheet&&[sheet.title containsString:@"地图工坊"],"M workshop sheet");
                if([sheet.delegate respondsToSelector:@selector(windowShouldClose:)])[sheet.delegate windowShouldClose:sheet];
                else [parent endSheet:sheet];
                break;
            }
            case 586:
                require(!parent.attachedSheet&&r.Page==Page::Hangar,"M closed");
                if(!exerciseMap.empty())press(13);
                break;
            case 590:
                if(!exerciseMap.empty()){
                    require(r.Game.terrain.imported()&&r.Game.traffic.targets.size()==r.PersonalMap->routes.size()&&
                        state.video.personalSun&&state.video.userTextures.size()>2&&r.Record.mapKey!=0,"custom flight");
                    input.key(bound(air::Act::Map),true);
                }
                break;
            case 592:
                if(!exerciseMap.empty()){
                    require(r.Page==Page::Fly&&r.Game.mapOpen&&r.Game.traffic.targets.at(0).travel>0.,"custom chart and route");
                    input.key(bound(air::Act::Map),false);press(117);
                }
                break;
            case 594:if(!exerciseMap.empty())press(118);break;
            case 596:
                if(!exerciseMap.empty()){
                    require(r.Playing&&r.Game.terrain.imported()&&r.ManualPlayback,"custom manual playback");
                    r.HandleControls(.25);
                }
                break;
            case 598:
                if(!exerciseMap.empty()){
                    require(r.Page==Page::ReplayDone,"short replay");
                    r.OpenHangar();r.PersonalMap.reset();
                    r.PlayTape(true);
                    require(!r.Playing&&r.Page==Page::Hangar,"reject custom replay on wrong map");
                }
                break;
            case 601:
                if(!exerciseMap.empty()){
                    require(!state.video.personalSun&&state.video.userTextures.empty(),"cleared custom materials");
                    r.PersonalMap=air_maplab::load(r.Home);
                    press('5');
                }
                break;
            case 603:if(!exerciseMap.empty())press(13);break;
            case 605:
                if(!exerciseMap.empty()){
                    require(!r.Game.terrain.personal()&&r.Game.drill.strike(),"dedicated mode ignores custom layout");
                    press('P');
                }
                break;
            case 607:if(!exerciseMap.empty())click(Hit::Hangar,0,-1);break;
            case 609:if(!exerciseMap.empty())press('1');break;
            case 611:if(!exerciseMap.empty())press(13);break;
            case 613:
                if(!exerciseMap.empty())require(r.Game.terrain.imported()&&r.Record.mapKey!=0,"layout restored on return");
                break;
            // Exercise the signed bundle itself. Preset switches and the
            // independent drop selector must not inherit the previous world.
            case 615:r.OpenHangar();press('1');break;
            case 616:require(!r.Installed[1]&&!r.Installed[2],"no maps shipped in app");click(Hit::ImportMap,0,-1);break;
            case 617:require(r.MapSlot==2&&r.Installed[1]&&r.Installed[2],"installed maps");click(Hit::SelectMap,1,-1);break;
            case 619:
                require(r.MapSlot==1&&r.PersonalMap&&r.PersonalMap->name=="攀升","select Iceland");
                click(Hit::Choose,int(Pick::MapDetail),1);break;
            case 621:press(13);break;
            case 624:
                require(r.Page==Page::Fly&&r.Game.terrain.imported()&&state.video.fine.active()&&
                    state.video.fine.total[0]==2183914&&r.Game.traffic.targets.size()==18,"Iceland high in bundle");
                require(!state.video.gpu.supportsBCTextureCompression||state.video.fine.normal.size()==131,
                    "Iceland BC5 in bundle");
                input.key(bound(air::Act::Map),true);break;
            case 627:
                require(r.Game.mapOpen,"Iceland map key");
                input.key(bound(air::Act::Map),false);press('P');break;
            case 629:click(Hit::Hangar,0,-1);break;
            case 631:click(Hit::SelectMap,2,-1);break;
            case 633:
                require(r.MapSlot==2&&r.PersonalMap&&r.PersonalMap->name=="航天基地","select SpaceCenter");
                click(Hit::Choose,int(Pick::MapDetail),0);break;
            case 635:press(13);break;
            case 638:
                require(r.Page==Page::Fly&&r.Game.terrain.imported()&&!state.video.fine.active()&&
                    state.video.fine.normal.empty()&&state.video.fine.cuts.empty()&&state.video.fine.retired==0&&r.Game.traffic.targets.size()==17,"SpaceCenter low, no stale normals");
                press('P');break;
            case 640:click(Hit::Hangar,0,-1);break;
            case 642:click(Hit::Choose,int(Pick::MapDetail),1);break;
            case 644:press(13);break;
            case 647:
                require(r.Game.terrain.imported()&&state.video.fine.active()&&state.video.fine.total[0]==9191881&&
                    state.video.fine.total[1]==2749131&&state.video.fine.cuts.size()==56&&state.video.fine.retired==16558&&
                    r.Game.traffic.targets.size()==17,"SpaceCenter high in bundle");
                require(!state.video.gpu.supportsBCTextureCompression||state.video.fine.normal.size()==66,
                    "SpaceCenter BC5 in bundle");
                if(state.video.gpu.supportsBCTextureCompression&&state.video.gpu.argumentBuffersSupport==MTLArgumentBuffersTier2){
                    const auto& layer=state.video.fine.atlas;
                    require(layer.slots==450&&layer.images.size()==1086&&layer.coverage[0]==7707623&&
                            layer.coverage[1]==2337329,"SpaceCenter mapped layers in signed app");
                }
                press('P');break;
            case 649:click(Hit::Hangar,0,-1);break;
            case 651:press('5');break;
            case 653:click(Hit::Choose,int(Pick::Course),9);break;
            case 655:click(Hit::Choose,int(Pick::DropMap),1);break;
            case 657:click(Hit::Choose,int(Pick::Location),0);break;
            case 659:click(Hit::Choose,int(Pick::Manual),1);break;
            case 661:press(13);break;
            case 664:
                require(r.Page==Page::Fly&&r.Game.drill.delivery()&&r.Game.terrain.imported()&&
                    state.video.fine.total[0]==2183914&&state.video.fine.cuts.empty()&&state.video.fine.retired==0&&r.Game.traffic.targets.empty()&&
                    r.MapSlot==2&&r.PersonalMap->name=="航天基地","isolated Iceland drop from SpaceCenter");
                press(bound(air::Act::Mark));break;
            case 667:
                require(r.Game.traffic.targets.size()==1&&r.Game.drill.suspended()&&
                    std::abs(r.Game.drill.pad.z-273.30)<.002,"volcano release");
                press('P');break;
            case 669:click(Hit::Hangar,0,-1);break;
            case 671:press('1');break;
            case 673:
                require(r.MapSlot==2&&!state.video.fine.active(),"back to hangar from Iceland drop");
                click(Hit::SelectMap,exerciseMap.empty()?0:3,-1);break;
            case 675:press(13);break;
            case 678:
                require(r.Page==Page::Fly&&!state.video.fine.active()&&state.video.fine.paint.empty()&&
                    r.Game.terrain.imported()==!exerciseMap.empty(),"restored stock/personal map");
                if(!exerciseMap.empty())require(r.MapSlot==3&&r.Game.traffic.targets.size()==4,"preserved personal deployment");
                press('P');break;
            case 680:click(Hit::Hangar,0,-1);break;
            case 682:press('5');break;
            case 684:click(Hit::Choose,int(Pick::Course),10);break;
            case 686:click(Hit::Choose,int(Pick::Evasive),2);break;
            case 688:click(Hit::Choose,int(Pick::LeadMode),3);break;
            case 690:click(Hit::Choose,int(Pick::Level),2);break;
            case 692:click(Hit::Choose,int(Pick::AAHealth),0);break;
            case 694:click(Hit::Choose,int(Pick::HeavyHealth),0);break;
            case 696:
                require(r.Pilot.opt.training.gun==1&&r.Pilot.opt.training.takeover&&r.Pilot.opt.training.standoff
                        &&r.Pilot.opt.difficulty==2,"hangar auto and hold-off range");press(13);break;
            case 699:{
                const auto& d=r.Game.drill;
                require(d.aa()&&d.standoff&&d.autopilot&&d.leadMode==2,"engage AA autopilot");
                for(int j=0;j<52;++j)r.HandleControls(.25);
                require(d.crewTravel>4.&&d.proHits>0&&d.hitReactions>0&&d.gap>=800.&&d.gap<=900.,
                        "takeover did not drive, hit and provoke a break");
                press(bound(air::Act::Mode));break;
            }
            case 701:require(!r.Game.drill.autopilot,"manual AA handoff");press(bound(air::Act::Mode));break;
            case 704:require(r.Game.drill.autopilot,"back to autopilot");press('P');break;
            case 706:click(Hit::Hangar,0,-1);break;
            case 708:press('2');break;
            case 710:click(Hit::Choose,int(Pick::Aircraft),0);break;
            case 712:click(Hit::Choose,int(Pick::Opponent),0);break;
            case 714:click(Hit::Choose,int(Pick::RivalStore),1);break;
            case 716:click(Hit::Choose,int(Pick::Style),2);break;
            case 718:require(r.Pilot.opt.rivalStore==1&&r.Pilot.opt.rivalStyle==2,"AI loadout and style");press(13);break;
            case 721:{
                const auto& enemy=r.Game.traffic.rivalPilot;
                require(r.Game.duel()&&enemy.primary==air::Weapon::Cannon25&&enemy.secondary==air::Weapon::JetRadar,
                        "single radar store");press('P');break;
            }
            case 723:click(Hit::Hangar,0,-1);break;
            case 725:press('3');break;
            case 727:click(Hit::Choose,int(Pick::Lesson),9);break;
            case 729:click(Hit::Choose,int(Pick::Lesson),16);break;
            case 731:require(r.Pilot.opt.lesson==16,"advanced syllabus");press(113);break;
            case 732:require(r.Page==Page::LessonNotice&&!r.Pilot.skipLessonNotice,"lesson notice recurs");click(Hit::SuppressLesson,0,-1);break;
            case 733:require(r.HideLessonNotice,"checked lesson notice");press(13);break;
            case 734:
                require(r.Demonstrate&&r.Game.inLesson(),"advanced demo");
                for(int j=0;j<22&&r.Game.courseStep.phase<2;++j)r.HandleControls(.25);
                require(r.Game.courseStep.phase==2,"orbit guided stage 3");press(bound(air::Act::Seat));break;
            case 737:
                require(r.Eye.pilot&&r.ObserverSeat==1,"cockpit observation");
                for(int j=0;j<210&&!r.Game.passed;++j)r.HandleControls(.25);
                require(r.Game.passed&&r.Game.courseStep.travel>=2.*air::pi,"hover full-orbit demonstration");break;
            case 742:press(113);break;
            case 745:require(!r.Demonstrate&&!r.Game.passed&&r.Game.courseStep.phase==0,"take over from orbit");press('P');break;
            case 747:click(Hit::Hangar,0,-1);break;
            case 749:press('5');break;
            case 751:click(Hit::Choose,int(Pick::Course),10);break;
            case 753:click(Hit::Choose,int(Pick::LeadMode),1);break;
            case 755:press(13);break;
            case 762:
                require(r.Game.drill.aa()&&!r.Game.drill.autopilot&&r.Game.drill.leadMode==1&&
                        state.video.glass.sampled>0,"scene-only sight did not sample a live game frame");break;
            case 764:press('P');break;
            case 766:click(Hit::Hangar,0,-1);break;
            case 768:press('4');break;
            case 770:click(Hit::Choose,int(Pick::Course),air::Arcade::swarm);break;
            case 772:click(Hit::Choose,int(Pick::SwarmMap),2);break;
            case 774:require(r.Pilot.opt.mappedSwarm(),"scattered selection");click(Hit::Choose,int(Pick::MapDetail),1);break;
            case 776:press(13);break;
            case 779:{
                const auto& a=r.Game.arcade;
                require(r.Page==Page::Fly&&a.scattered&&r.Game.terrain.imported()&&state.video.fine.active()&&
                        r.Game.traffic.targets.size()==size_t(a.rules.personnel)&&r.MapSlot==(exerciseMap.empty()?0:3),
                        "SpaceCenter isolated stinger field / workshop state");
                for(const auto& t:r.Game.traffic.targets)require(t.kind==air::Unit::Infantry,"ordinary garrison leaked");
                for(int j=0;j<32&&r.Page==Page::Fly;++j)r.HandleControls(.25);
                require(a.launched>0,"SpaceCenter did not release a real Stinger");
                require(r.SaveTape(true),"scattered tape");press('P');break;
            }
            case 781:click(Hit::Hangar,0,-1);break;
            case 783:press(118);break;
            case 785:require(r.Playing&&r.Game.arcade.scattered&&r.Game.terrain.imported(),"replay base");press('P');break;
            case 787:click(Hit::Hangar,0,-1);break;
            case 789:click(Hit::Choose,int(Pick::SwarmMap),0);break;
            case 791:press(13);break;
            case 793:require(!r.Game.terrain.imported()&&!r.Game.arcade.scattered&&r.Game.arcade.mode==5,"Frost Bay reset");press('P');break;
            case 795:click(Hit::Hangar,0,-1);break;
            case 797:press('3');break;
            case 799:press(13);break;
            case 801:{
                air::Pilot q;
                require(r.Game.inLesson()&&r.Page==Page::Fly&&r.Pilot.skipLessonNotice&&q.load(state.video.content/"Flight",r.Profile)&&q.skipLessonNotice,"persisted lesson opt-out");
                press('P');break;
            }
            case 803:click(Hit::Hangar,0,-1);break;
            case 805:press('5');break;
            case 807:click(Hit::Choose,int(Pick::Course),10);break;
            case 810:require(r.Page==Page::Hangar&&r.Pilot.gunner(),"return to AA hangar");break;
            default:break;
        }
        if(n>=70&&n<78)input.move(18.,5.);
    }
};
