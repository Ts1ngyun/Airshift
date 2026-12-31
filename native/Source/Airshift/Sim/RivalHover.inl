// Airshift's opponent flies on the player's inputs. This history only gates
// the mode key. A crossing, a proximity pass, and a safe opportunity are
// distinct observations. None of them changes the airframe's actual cooldown.
void Dogfight::watchMerge(const Jet& p,const Terrain& land){
    auto& w=window;
    const Vec3 d=p.pos-body.pos,v=body.vel-p.vel,axis=d.unit();
    const Vec3 f=body.rot.forward(),other=p.rot.forward();
    const double span=d.length(),front=dot(f,axis),aspect=-dot(other,axis);
    const double closing=dot(v,axis);
    // A head-on can end in an offset pass. Count the approach as well
    // as the closest portion, even between trigger checks or during a turn.
    const bool opposed=dot(f,other)<-.28;
    const bool head=span<590.&&front>.55&&aspect>.55&&closing>48.;
    const bool pass=span<380.&&opposed&&v.length()>56.;
    if(head||pass){
        w.lastMerge=age;
        w.separated=false;
    }
    if(span<295.){
        w.lastClose=age;
        w.separated=false;
    }
    if(span>615.&&closing<0.)w.separated=true;
    if(span<840.&&aspect>.54)w.lastAim=age;
    if(body.mode==JetMode::Leaving)w.lastExit=age;
    // Refresh on the actual decision tick as well as during observation.
    const bool decision=body.mode==JetMode::Cruise&&span<1001.&&
        (p.cfg.aircraft==int(Unit::Jet)?age>=plan.nextCheck:
         plan.intent==Intent::Standoff||plan.intent==Intent::Climb);
    if(decision||age-w.lastView>=.10){
        w.visible=span<1300.&&land.trace(body.pos,p.pos)>=span-.01;
        w.lastView=age;
    }
    // A single frame of the other nose moving off-axis is insufficient.
    const bool clear=w.visible&&front>.43&&aspect<-.10&&span>410.&&
                     age-plan.lastThreat>3.&&age-plan.lastHit>2.;
    w.clearTime=clear?std::min(4.,w.clearTime+dt):0.;
}
bool Dogfight::canConvert(const Jet& p,const Target& hull,HoverUse use)const{
    using namespace spar;
    const auto& w=window;
    if(!w.enabled)return true;
    if(!enabled||p.crashed||!w.separated||!w.visible||hull.hp<48.||
       age-w.lastMerge<12.||age-w.lastClose<8.||
       age-plan.lastThreat<5.||age-plan.lastHit<4.||
       body.mode!=JetMode::Cruise||body.cool>dt+1.e-8||body.hot||
       plan.cooling||rack.empty()||rack.front().repairLeft>0.)return false;
    const auto& cannon=rack.front();
    const double heat=cannon.mag(primary).heat;
    const Vec3 d=p.pos-body.pos,axis=d.unit(),enemy=p.rot.forward();
    const double gap=d.length(),front=dot(body.rot.forward(),axis),aspect=-dot(enemy,axis);
    const double closing=dot(body.vel-p.vel,axis);
    const double transition=body.transitionDuration();
    const double committed=transition+clamp(body.cfg.cooldown,.1,6.);
    if(use!=HoverUse::Intercept){
        // The longer-range 25 mm option is deliberate against a hovering
        // attack helicopter. Allow it before a merge, but never chase a
        // receding target into a conversion or turn a cool gun into a stop.
        const bool heavy=p.cfg.aircraft==int(Unit::Heavy);
        if(age-w.lastExit<(heavy?18.:23.)||heat>.58)return false;
        if(use==HoverUse::Top){
            // A lower pass is viable only from a sustained blind side.
            // If their nose is swinging up, stay on the wing.
            const bool blind=w.clearTime>.72&&aspect<-.46&&age-w.lastAim>2.5&&
                             std::abs(p.pitchRate)<.21;
            return heavy&&age-w.lastTop>41.&&-d.z>295.&&gap<874.&&flat(d)>85.&&
                   (blind||-d.z>697.);
        }
        if(front<.77||gap>990.||-d.z>615.||gap<(heavy?790.:660.))return false;
        if(!heavy&&(aspect>.25||age-w.lastAim<3.||plan.watching))return false;
        const Vec3 end=d+p.vel*committed-body.vel*(transition*.48);
        return end.length()>(heavy?716.:530.)&&end.length()<990.;
    }
    // A wing-to-wing intercept must buy a better shot than staying in
    // cruise. Keep speed through the opening, through close crossings and
    // when a good firing solution already exists.
    if(style==0||age<16.||age-w.lastExit<34.||age-w.lastAim<2.||
       w.clearTime<.78||gap<440.||gap>780.||aspect>-.24||front<.70||
       closing<15.||closing>106.||heat>.5||body.heat>.81||
       std::abs(plan.turnRate)>.61||age<plan.avoidUntil+1.5||
       age<plan.hold+1.8||plan.jetPass||leg!=Leg::Pursuit)return false;
    const auto sight=body.camera().aimDir;
    if(dot(sight,aim.unit())>std::cos(6.*rad))return false;
    // Avoid the predicted gun arc throughout the transition AND recovery.
    // Predict both a continuing turn and a pilot rolling out to wings level.
    for(double seconds:{transition*.55,transition,committed,committed+.62}){
        const auto shift=body.vel*std::min(.48*transition,.81*seconds);
        for(double rate:{plan.turnRate,0.}){
            const Vec3 exit=d+curve(p.vel,rate,seconds)-shift;
            const auto facing=Quat::axis({0.,0.,1.},rate*seconds).rotate(enemy);
            if(exit.length()<355.||exit.length()>973.||dot(-exit.unit(),facing)>.36||
               std::abs(pitch(exit))>.54)return false;
        }
    }
    return true;
}
bool Dogfight::abandonHover(const Jet& p,HoverUse use)const{
    if(!window.enabled)return false;
    const auto d=p.pos-body.pos;
    const double range=d.length(),front=dot(body.rot.forward(),d.unit()),aspect=dot(p.rot.forward(),-d.unit());
    const double held=age-plan.lastHover-body.transitionDuration();
    if(!enabled||p.crashed||!window.visible||age-plan.lastHit<1.||age-plan.lastThreat<2.||
       age-window.lastMerge<12.||age-window.lastClose<8.||range>1010.||
       (held>.15&&plan.cooling))return true;
    if(use==HoverUse::Intercept){
        return aspect>.14||range<350.||front<.32||held>2.1||
               (held>1.1&&age-lastBurst>.75);
    }
    if(use==HoverUse::Top){
        // On a steep approach the nose may only just be arriving as
        // the conversion ends. Finish lining up only if still clear.
        const bool linedUp=dot(body.camera().aimDir,aim.unit())>std::cos(8.*rad);
        return (aspect>.48&&range<720.)||held>2.8||
               (held>(linedUp?2.18:1.85)&&age-lastBurst>1.3);
    }
    const bool heavy=p.cfg.aircraft==int(Unit::Heavy);
    return range<(heavy?728.:528.)||(!heavy&&aspect>.46)||
           held>(heavy?3.25:2.2)||(held>1.45&&age-lastBurst>.93);
}
