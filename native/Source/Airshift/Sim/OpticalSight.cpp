#include "OpticalSight.h"
#include <cmath>
namespace air {
void OpticalSight::clear(){
    write=samples=0;confidence=size=distance=radial=0.;last=processed=-1.;
    origin=bearing=rate=curve=scaleAt={};trail={};previousScale=0.;scaleTime=settleUntil=-1.;
}
void OpticalSight::ingest(const GlassView& v,std::span<const uint8_t> values){
    const auto w=v.width,h=v.height;
    if(w<24||h<24||w>2048||h>2048||size_t(w*h)!=values.size()||
       !(v.focal>0.)||!std::isfinite(v.focal)||!std::isfinite(v.time)||!v.lens.valid()||
       !std::isfinite(v.cx)||!std::isfinite(v.cy)||!std::isfinite(v.boreOffsetY)||
       std::abs(v.cy+v.boreOffsetY)>h*2||std::abs(v.cx)>w*2||std::abs(v.cy)>h*2||
       v.focal>1.e6||!(std::abs(1.-v.rotation.length2())<1.e-3)){clear();return;}
    if(v.time<=processed)return;
    if(last>=0.&&v.time-last>.17)clear();
    processed=v.time;
    // Connected dark marks against the sky. Large connected regions (terrain,
    // AA model, clouds) and tiny isolated sparkles are discarded.
    const double elapsed=last>=0.?v.time-last:0.;
    const auto predicted=(projected(elapsed)*distance+(origin-v.lens)).unit();
    const auto local=v.rotation.conj().rotate(predicted);
    const bool known=samples>0&&local.x>.25;
    const double px=known?v.cx+local.y*v.focal/local.x:v.cx;
    const double py=known?v.cy-local.z*v.focal/local.x:v.cy+v.boreOffsetY;
    // Limit first acquisition in angular as well as pixel space. On a
    // wide lens the road, a wheel or a cloud can otherwise seed a track.
    const double win=known?std::max(8.,v.focal*(.009+.07*elapsed)+(samples<4?v.focal*.12*elapsed:0.)):
                           std::min(.46*std::min(w,h),.16*v.focal);
    if(known&&(px<0.||px>=w||py<0.||py>=h)){clear();processed=v.time;return;}
    const int x0=std::max(0,int(px-win)),x1=std::min(w-1,int(px+win));
    const int y0=std::max(0,int(py-win)),y1=std::min(h-1,int(py+win));
    seen.assign(values.size(),0);
    int bestN=0;
    double score=0.,bx=0.,by=0.,bs=0.;
    constexpr int gate=28;
    for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
        const int n=y*w+x;
        if(values[n]<gate||seen[n])continue;
        int left=w,top=h,right=0,bottom=0,peak=0;
        double mass=0.,sx=0.,sy=0.;
        flood.clear();flood.push_back(n);seen[n]=1;
        for(size_t i=0;i<flood.size();++i){
            const int at=flood[i],yy=at/w,xx=at-yy*w;
            left=std::min(xx,left);right=std::max(xx,right);top=std::min(yy,top);bottom=std::max(yy,bottom);
            const int c=values[at];peak=std::max(peak,c);
            double m=std::min(115,c);
            mass+=m;sx+=(xx+.5)*m;sy+=(yy+.5)*m;
            for(int v0=std::max(0,yy-1);v0<=std::min(h-1,yy+1);++v0)
            for(int u=std::max(0,xx-1);u<=std::min(w-1,xx+1);++u){
                const int nxt=v0*w+u;
                if(!seen[nxt]&&values[nxt]>=gate){seen[nxt]=1;flood.push_back(nxt);}
            }
        }
        const int count=int(flood.size()),dx=right-left+1,dy=bottom-top+1;
        if(count<3||peak<47||left<2||top<2||right>w-3||bottom>h-3)continue;
        if(std::max(dx,dy)>std::max(15.,v.focal*.055)||std::max(dx,dy)>7*std::min(dx,dy)||
           count<dx*dy*.09||count>v.focal*v.focal*.0019)continue;
        // Normalise by the long principal axis of this *image patch*.
        // A helicopter crossing the bore exposes its tail and rotor disk.
        // Counting all those pixels as a head-on fuselage gives a fictitious
        // closing speed even when the pilot is holding range.
        const double centreX=sx/mass,centreY=sy/mass;
        double xx=0.,xy=0.,yy=0.,denseX=0.,denseY=0.,dense=0.;
        const int ring=std::max(1,int(std::round(.21*std::sqrt(count))));
        for(const int at:flood){
            const int u=at%w,row=at/w;
            const double m=std::min(115,int(values[at]));
            const double x0=u+.5-centreX,y0=row+.5-centreY;
            // The outline and its area must use the same support. Low-contrast
            // edge pixels extend a silhouette even when its centre stays dark.
            xx+=x0*x0;xy+=x0*y0;yy+=y0*y0;
            // Re-centre on the dense core instead of a detached rotor tip.
            if(u<ring||u>=w-ring||row<ring||row>=h-ring)continue;
            const int near=int(values[at-ring]>=gate)+int(values[at+ring]>=gate)+
                           int(values[at-ring*w]>=gate)+int(values[at+ring*w]>=gate);
            const double vote=m*near*near;
            dense+=vote;denseX+=vote*x0;denseY+=vote*y0;
        }
        const double spread=std::sqrt((xx+yy+std::hypot(xx-yy,2.*xy))*.5/count+1./12.);
        const double length=spread/std::sqrt(count);
        const double flank=smooth(.397,.59-.047*smooth(40.,122.,count),length)*smooth(6.,23.,count);
        const double focalScale=1.+.79*flank;
        const double recenter=.76*smooth(16.,120.,count)/std::max(1.,dense);
        const double cx=centreX+recenter*denseX,cy=centreY+recenter*denseY;
        const double off=std::hypot(cx-px,cy-py);
        if(off>win)continue;
        // Avoid jumping straight from a recently occluded fuselage to
        // a projectile, cloud corner or distant speck. This short gate uses
        // only the last angular observation, never an actor or a depth map.
        const double gap=v.time-scaleTime;
        if(!known&&previousScale>0.&&gap>0.&&gap<.42){
            const auto candidate=v.rotation.rotate({1.,(cx-v.cx)/v.focal,(v.cy-cy)/v.focal}).unit();
            const auto old=v.rotation.conj().rotate(scaleAt);
            if(old.x>.85&&(candidate-scaleAt).length()>.008+.106*gap)continue;
        }
        // A rectilinear pixel subtends cos(theta)^3 / focal^2 steradians.
        // In the wide chase camera the bore can be well above the lens axis.
        const double u=(cx-v.cx)/v.focal,t=(cy-v.cy)/v.focal;
        const double side=std::sqrt(double(count));
        const double extent=side*std::pow(1.+u*u+t*t,-.75)/(v.focal*focalScale);
        // Synthetic optics calibration for the AH-1035D as drawn in Airshift.
        // The rendered dark patch is smaller than its rotating rotor diameter.
        const double expected=known?size:.0037;
        const double mismatch=std::abs(std::log(extent/expected));
        if(known&&mismatch>1.05)continue;
        // With several dark patches prefer the substantial one. This is
        // particularly important when a thin tail boom splits off on zoom.
        const double weight=(.55+.45*sat(peak/98.))*smooth(1.,4.,side)*std::pow(side,.48)*.5*
            std::exp(-.80*mismatch*mismatch-(known?4.7:1.9)*off*off/(win*win));
        if(weight>score){score=weight;bx=cx;by=cy;bs=extent;bestN=count;}
    }
    if(!bestN||score<.052){
        confidence*=.70;
        if(last>=0.&&elapsed>.10){
            const bool stable=samples>=10||v.time<settleUntil;
            const double s=distance,t=last;const auto where=bearing;
            clear();
            if(stable){scaleAt=where;previousScale=s;scaleTime=t;}
        }
        processed=v.time;return;
    }
    const auto ray=v.rotation.rotate({1.,(bx-v.cx)/v.focal,(v.cy-by)/v.focal}).unit();
    if(samples&&elapsed<=1.e-5)return;
    if(!samples){
        // Smoke or a tracer can split one patch into tiny fragments. Reuse
        // the last measured scale only if a nearby patch is found soon after
        // that interruption. Start its direction and velocity from scratch.
        const double age=v.time-scaleTime;
        const bool near=previousScale>0.&&age>0.&&age<.46&&
                        (ray-scaleAt).length()<.007+.122*age;
        size=bs;
        if(near){
            distance=previousScale;
            const double low=1.-smooth(595.,904.,v.focal);
            size=(2.774+.18*low)/distance;
            settleUntil=v.time+.70;
        }
        previousScale=0.;scaleTime=-1.;scaleAt={};
        bearing=ray;rate={};radial=0.;
    }
    const double beta=1.-std::exp(-elapsed/.31);
    size+=clamp(bs-size,-size*.28,size*.28)*beta;
    // Use an angular reference, independent of render scale. The footprint
    // of very small patches is biased upwards because connected components
    // need at least three pixels. Fade out the subpixel correction above 1x.
    const double lowRes=1.-smooth(595.,904.,v.focal);
    const double footprint=2.774+.18*lowRes+.058*smooth(.0037,.0052,size);
    const double raw=clamp(footprint/size,150.,1650.);
    const double old=distance;
    const bool settling=v.time<settleUntil;
    distance=samples||settling?mix(distance,raw,1.-std::exp(-elapsed/.19)):raw;
    if(samples>8||settling){
        const double follow=settling?31.:47.+115.*smooth(.24,.40,std::abs(raw-old)/old);
        distance=clamp(distance,old-follow*elapsed,old+follow*elapsed);
    }
    if(samples>3)radial=mix(radial,clamp((distance-old)/elapsed,-34.,34.),1.-std::exp(-elapsed/.57));
    trail[write]={ray,v.lens,v.time};write=(write+1)%int(trail.size());
    samples=std::min(samples+1,int(trail.size()));
    // Fit angular drift to multiple reprojected observations. Camera rotation,
    // including zoom and the switch to first person, is removed per frame.
    // Remove apparent motion from driving or rocking the AA camera. Place
    // past samples at the range inferred from image size and re-project
    // them from the current lens. No world object coordinates are available.
    std::array<Vec3,decltype(trail){}.size()> rays{};
    for(int i=0;i<samples;++i){
        const auto& p=trail[size_t(i)];
        rays[i]=(p.direction*(distance+radial*(p.when-v.time))+(p.lens-v.lens)).unit();
    }
    Vec3 sum{},sumT{};
    double sw=0.,st=0.,stt=0.;
    for(int i=0;i<samples;++i){
        const auto& p=trail[size_t(i)];
        const double a=p.when-v.time;
        if(a<-.21)continue;
        const double k=1./(1.+a*a*19.);
        sw+=k;st+=a*k;stt+=a*a*k;sum+=rays[i]*k;sumT+=rays[i]*(a*k);
    }
    const auto oldRate=rate,oldCurve=curve;
    const double div=sw*stt-st*st;
    if(div>.002){
        auto drift=(sumT*sw-sum*st)/div;
        drift-=ray*dot(drift,ray);
        if(drift.length()>.21)drift=drift.unit()*.21;
        rate=mix(rate,drift,1.-std::exp(-elapsed/.053));
        bearing=((sum-drift*st)/sw).unit();
    }else bearing=ray;
    // Longer fit for a bend in the trail. Work with elapsed game time,
    // not frame counts. A centred, orthogonal basis avoids subtracting
    // nearly equal large timestamps when the render cadence varies.
    curve={};
    const double window=mix(.84,.65,smooth(1050.,2050.,v.focal));
    Vec3 centre{};
    double mean=0.,age=0.;
    int n=0;
    for(int i=0;i<samples;++i){
        const auto& p=trail[size_t(i)];
        if(v.time-p.when>window)continue;
        age=std::max(age,v.time-p.when);
        mean+=p.when-v.time;
        centre+=rays[i];++n;
    }
    if(n>=9&&age>.38){
        mean/=n;centre/=n;
        double xx=0.,xxx=0.;
        Vec3 linear{};
        for(int i=0;i<samples;++i){
            const auto& p=trail[size_t(i)];
            if(v.time-p.when>window)continue;
            const double x=p.when-v.time-mean;
            xx+=x*x;xxx+=x*x*x;linear+=(rays[i]-centre)*x;
        }
        const double skew=xxx/xx;
        linear/=xx;
        double zz=0.;
        Vec3 quadratic{};
        for(int i=0;i<samples;++i){
            const auto& p=trail[size_t(i)];
            if(v.time-p.when>window)continue;
            const double x=p.when-v.time-mean;
            const double z=x*x-xx/n-skew*x;
            zz+=z*z;quadratic+=(rays[i]-centre)*z;
        }
        if(zz>1.e-6){
            quadratic/=zz;
            const auto atEnd=(centre-linear*mean+quadratic*(mean*mean-xx/n+skew*mean)).unit();
            const double stable=smooth(.38,.61,age)*
                (1.-smooth(.0018,.0048,(bearing-atEnd).length()));
            auto slope=linear-quadratic*(2.*mean+skew);
            slope-=atEnd*dot(atEnd,slope);
            quadratic-=atEnd*dot(atEnd,quadratic);
            if(slope.length()>.21)slope=slope.unit()*.21;
            if(quadratic.length()>.014)quadratic=quadratic.unit()*.014;
            // Reject one-frame pixel jumps without adding a frame of
            // latency to a gradual turn: advance the previous fit first.
            const double fresh=1.-std::exp(-elapsed/.023);
            const auto prior=oldRate+oldCurve*(2.*elapsed);
            rate=mix(rate,mix(prior,slope,fresh),stable);
            rate-=bearing*dot(rate,bearing);
            curve=mix(oldCurve,quadratic,fresh)*stable;
        }
    }
    origin=v.lens;last=v.time;
    confidence=std::min(1.,confidence+.28*clamp(score*3.,.55,1.));
}
} // namespace air
