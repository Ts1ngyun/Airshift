// Thin native host for the same menu state machine, simulation and HUD.
// These declarations complete FAirshiftRun in the generated platform adapter.
    bool RequestLivery=false,RequestMap=false;
    air::MapLayoutPtr PersonalMap;
    // Only one editable workshop project. Switching to a bundled range never
    // writes to that project, including when a replay opens another map.
    int MapSlot=0,RequestPreset=-1;
    bool HasDraft=false,HasImport=false,RequestZip=false;
    std::array<bool,3> Installed{true,false,false};
    std::function<air::MapLayoutPtr()> IcelandDrop,SpaceField;
    air::MapLayoutPtr swarmField()const{
        if(MapSlot==2&&PersonalMap)return PersonalMap;
        return SpaceField?SpaceField():nullptr;
    }
    air::MapLayoutPtr dropField()const{
        if(MapSlot==1&&PersonalMap)return PersonalMap;
        return IcelandDrop?IcelandDrop():nullptr;
    }
    EFlightPage Back=EFlightPage::Fly;
    air::FixedClock Clock;
    air::FlightBook Book;
    double ChangedAt=0.,SelectionAt=0.;
    int ChallengePage=air::Arcade::swarm;
    air::hangar::Orbit Showroom;
    int SliderRow=-1;
    double RailX=0.,RailWidth=1.;
    bool ManualPlayback=false;
    air::Tape Record,Playback;
    size_t PlayingTick=0,PlayingEdit=0;
    int ObserverSeat=0;
    bool Initialized=true,ReplayingSaved=true,Quit=false;
    double UISeconds=0,MessageUntil=0,InputClock=0;
    FString Message;
    fs::path Home,Profile;
    std::function<void(const std::int16_t*,size_t)> audio;
    std::function<void()> flush;
    bool CommitDraft();
    void OpenHangar();
    void Pick(air::hangar::Pick Which,int Value);
    int Encounter=0;
    bool LessonPreview=false,HideLessonNotice=false;
    void StartRound(bool Show=false,bool Agreed=false);
    void PlayTape(bool Manual=false);
    void Change(EFlightPage dest);
    void ApplyMenu(bool restart);
    void PlanClick(EPlanClick action,int row=-1);
    std::optional<std::string> scriptName;
    std::optional<std::string> RequestPlanName(const std::string& initial){
        if(scriptName)return std::exchange(scriptName,std::nullopt);
        auto* alert=[[NSAlert alloc] init];
        alert.messageText=@"方案名称";
        alert.informativeText=air_copy::label(@"请输入 1 到 12 个字符。同一类方案不能重名。");
        auto* edit=[[NSTextField alloc] initWithFrame:NSMakeRect(0,0,316,27)];
        edit.stringValue=[NSString stringWithUTF8String:initial.c_str()];
        edit.maximumNumberOfLines=1;
        alert.accessoryView=edit;
        [alert addButtonWithTitle:@"确定"];
        NSButton* cancel=[alert addButtonWithTitle:@"取消"];cancel.keyEquivalent=@"\033";
        alert.window.initialFirstResponder=edit;
        [edit selectText:nil];
        if([alert runModal]!=NSAlertFirstButtonReturn)return std::nullopt;
        return std::string(edit.stringValue.UTF8String);
    }
    void Activate(EHot action,int arg=0,int row=-1);
    void Navigate();
    void HandleControls(double seconds);
    void MirrorSettings(){}
    void Toast(const FString& s){Message=s;MessageUntil=UISeconds+2.5;}
    void SaveProfile(){if(!Pilot.save(Profile))Toast("未能保存本地设置");}
    bool SaveTape(bool manual=false){
        if(Playing||Record.data.size()<2||(!manual&&ReplayingSaved))return false;
        const bool valid=Record.save(Home/(manual?"manual.flight":"last.flight"));
        if(valid&&!manual)ReplayingSaved=true;
        return valid;
    }
    void Exit(){SaveTape();SaveProfile();Quit=true;}
    void ClockStep(const air::Command& cmd){
        const bool release=Game.releasing();
        if(release)Game.advanceCrash();else Game.step(cmd);
        if(!release&&!Playing&&Record.data.size()<4320000){Record.data.push_back(cmd);ReplayingSaved=false;}
        if(audio)audio(Game.pcm.data(),Game.pcm.size());
    }
    void begin(const fs::path& home){
        Home=home;Profile=home/"settings.cfg";
        fs::create_directories(home);
        if(!Pilot.opt.readNotice){
            air::hangar::firstFlight(Pilot.opt);
            Game.reset(Pilot.opt);Change(EFlightPage::Notice);
        }else OpenHangar();
    }
    double Aspect() const {return double(ViewWidth)/std::max(ViewHeight,1);}
    void frame(double now,double elapsed,int w,int h){
        ViewWidth=w;ViewHeight=h;UISeconds+=elapsed;
        if(elapsed>1.e-6)FPS=air::mix(FPS,1./elapsed,FPS>0?.065:1.);
        InputClock=now;
        HandleControls(elapsed);
        Eye=CurrentView();
        if(Preview())Eye=air::hangar::preview(Eye,Game.opt.aircraft,double(w)/h,UISeconds,Showroom,Pilot.opt.course>=5);
    }
