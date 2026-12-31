// Continuous closest contact of the same probes that handle ground strikes.
// Bounding spheres reject distant actors only, never decide a hit. Relative
// displacement includes roll and pitch at a wingtip and at the end of a tail.
AirImpact airImpact(const AirSweep& a,const AirSweep& b){
    using namespace contact_detail;
    const auto reach=[](int k){return k==3?19.:k==2?11.:8.3;};
    const double span=reach(a.kind)+reach(b.kind)+(a.to-a.from).length()+(b.to-b.from).length();
    if((a.from-b.from).length2()>span*span)return {};
    Shape a0(a.kind,a.lastBlend,a.gear),a1(a.kind,a.blend,a.gear);
    Shape b0(b.kind,b.lastBlend,b.gear),b1(b.kind,b.blend,b.gear);
    for(int i=0;i<b0.count;++i){
        b0.parts[i].relative=b.from+b.prior.rotate(b0.parts[i].relative);
        b1.parts[i].relative=b.to+b.rot.rotate(b1.parts[i].relative)-b0.parts[i].relative;
    }
    AirImpact result;
    double first=2.,rank=-1.;
    // Relative inertia factors and impact tolerances are training parameters.
    constexpr double mass[]{1.12,.68,1.,1.64};
    const double ma=mass[a.kind],mb=mass[b.kind];
    for(int i=0;i<a0.count;++i){
        const auto& pa=a0.parts[i];
        const auto start=a.from+a.prior.rotate(pa.relative);
        const auto step=a.to+a.rot.rotate(a1.parts[i].relative)-start;
        for(int k=0;k<b0.count;++k){
            const auto& pb=b0.parts[k];
            const auto local=start-pb.relative;
            const auto move=step-b1.parts[k].relative;
            const double radius=pa.radius+pb.radius;
            const double c=local.length2()-radius*radius;
            const double d=dot(local,move),v2=move.length2();
            if(v2<1.e-16||d>=0.)continue;
            const double disc=d*d-v2*c;
            if(disc<0.)continue;
            const double when=c<=0.?0.:c/(-d+std::sqrt(disc));
            if(when>1.||when>first+1.e-6)continue;
            const auto sep=local+move*when;
            const auto normal=sep.length2()>1.e-16?sep.unit():(-move).unit();
            const auto relative=move/dt;
            const double closing=-dot(relative,normal);
            if(closing<=1.e-5)continue;
            const double penetration=std::max(0.,radius-sep.length());
            const double priority=closing*dt+penetration;
            if(when>=first-1.e-6&&priority<=rank)continue;
            rank=priority;first=when;
            const double slide=(relative+normal*closing).length();
            const auto point=start+step*when-normal*(pa.radius-.5*penetration);
            const auto contact=[&](const AirSweep& body,Station part,double share,double sign){
                const double fragile=part==Station::Rotor?1.22:part==Station::Wing?1.10:1.;
                const double speed=std::max(0.,std::hypot(closing,.16*slide)-1.7);
                const double damage=std::min(200.,(1.16*speed+.060*speed*speed)*share*fragile);
                SurfaceContact hit{ContactSkin::Aircraft,point,normal*sign,when,penetration};
                return Strike{part,hit,relative*sign,point-mix(body.from,body.to,when),closing,slide,damage,damage>=100.};
            };
            const double weightA=mb/(ma+mb),weightB=ma/(ma+mb);
            result.a=contact(a,pa.station,2.*weightA,1.);
            result.b=contact(b,pb.station,2.*weightB,-1.);
            const double kick=1.13*closing;
            const double push=penetration+.008+kick*dt*(1.-when);
            result.impulseA=normal*(kick*weightA);result.impulseB=-normal*(kick*weightB);
            result.shiftA=normal*(push*weightA);result.shiftB=-normal*(push*weightB);
        }
    }
    return result;
}
