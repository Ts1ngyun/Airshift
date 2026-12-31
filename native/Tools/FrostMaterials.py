"""Frost Bay. UE material graphs, called by the UEAssets editor script.
Everything in Fields/ is generated in FrostFields.cpp in linear space.
The upper hemisphere stores the result of a volumetric light integration.
"""
world=["PositionWS","Eye","Axis","CameraWS","SolarMask","SparkA","SparkB","Watts"]
sun="""
float3 L=normalize(float3(.47,.58,.67));
float3 S=float3(1.0,.885,.728);
float3 E=normalize(Eye.xyz);
float lightAngle=saturate(dot(-E,L));
float glow=pow(lightAngle,7.);
float3 rim=lerp(float3(.557,.664,.745),float3(.962,.914,.821),glow);
"""
surface=sun+"""
float3 W=PositionWS.xyz*.01;
float D=length(PositionWS.xyz-CameraWS.xyz)*.01;
float3 N=normalize(Axis.xyz);
N*=dot(N,E)<0.?-1.:1.;
float3 H=normalize(E+L+float3(1e-5,0.,0.));
float NL=saturate(dot(N,L));
float NV=saturate(dot(N,E));
float3 haze=lerp(float3(.242,.334,.417),float3(.746,.697,.601),.76*glow);
float3 key=1.89*S*NL;
float3 bounce=lerp(float3(.158,.149,.132),float3(.285,.369,.456),saturate(.51+.49*N.z));
// Height along the sun ray, in metres. The secondary projection covers the
// airport and the central bridges at double the spatial sampling density.
float2 tile=W.xy-W.z*float2(.47,.58)/.67;
float2 wide=tile/7680.;
float2 inner=(tile-float2(180.,294.))/1664.;
float innerDist=max(abs(inner.x),abs(inner.y));
bool detailed=innerDist<.497;
float2 px=((detailed?inner:wide)+.5)*4096.-.5;
float2 cell=floor(px)+.5;
float2 k=frac(px);
float4 scale=detailed?float4(0.,0.,65280.,255.):float4(65280.,255.,0.,0.);
float4 occ;
occ.x=dot(scale,Texture2DSampleLevel(SolarMask,SolarMaskSampler,cell/4096.,0.));
occ.y=dot(scale,Texture2DSampleLevel(SolarMask,SolarMaskSampler,(cell+float2(1.,0.))/4096.,0.));
occ.z=dot(scale,Texture2DSampleLevel(SolarMask,SolarMaskSampler,(cell+float2(0.,1.))/4096.,0.));
occ.w=dot(scale,Texture2DSampleLevel(SolarMask,SolarMaskSampler,(cell+1.)/4096.,0.));
float bias=(detailed?.29:1.09)/max(.28,NL);
float4 heightGap=occ*(1./32.)-16.-W.z;
float4 blocked=smoothstep(bias,bias+.87+.006*saturate(heightGap/65.),heightGap);
float2 row=lerp(blocked.xz,blocked.yw,k.x);
float shadow=lerp(row.x,row.y,k.y);
// Never blend packed depth bytes. Blend filtered visibility across the
// airport cascade, using the second lookup only in a 51 m transition.
if(detailed && innerDist>.466){
    float2 outerPx=(wide+.5)*4096.-.5;
    float2 outerCell=(floor(outerPx)+.5)/4096.;
    float2 outerK=frac(outerPx);
    float4 wideHeights;
    float4 wideScale=float4(65280.,255.,0.,0.);
    wideHeights.x=dot(wideScale,Texture2DSampleLevel(SolarMask,SolarMaskSampler,outerCell,0.));
    wideHeights.y=dot(wideScale,Texture2DSampleLevel(SolarMask,SolarMaskSampler,outerCell+float2(1.,0.)/4096.,0.));
    wideHeights.z=dot(wideScale,Texture2DSampleLevel(SolarMask,SolarMaskSampler,outerCell+float2(0.,1.)/4096.,0.));
    wideHeights.w=dot(wideScale,Texture2DSampleLevel(SolarMask,SolarMaskSampler,outerCell+1./4096.,0.));
    float wideBias=1.09/max(.28,NL);
    float4 outerBlock=smoothstep(wideBias,wideBias+.81,wideHeights*(1./32.)-16.-W.z);
    float2 outerRow=lerp(outerBlock.xz,outerBlock.yw,outerK.x);
    shadow=lerp(shadow,lerp(outerRow.x,outerRow.y,outerK.y),smoothstep(.466,.497,innerDist));
}
shadow*=1.-smoothstep(.472,.499,max(abs(wide.x),abs(wide.y)));
// A drifting soft cloud field in the same sun projection for every object.
// Time is simulation time, so pausing and recording are stable.
float2 deck=(tile+float2(-3.1,1.65)*Watts.z)*.0031;
float cloudField=.5+.21*sin(deck.x+.65*sin(deck.y))+.181*cos(deck.y*1.47-.72*deck.x)
    +.154*sin(2.42*deck.x+1.44*deck.y)+.07*sin(3.48*deck.y-.97*deck.x);
float skylight=smoothstep(.26,.82,cloudField)*(1.-smoothstep(1170.,1940.,W.z));
float exposureSun=(1.-.96*shadow)*(1.-.37*skylight);
key*=exposureSun;
bounce*=(1.-.23*shadow)*(1.-.07*skylight);
// Integrate a cool marine layer between viewer and visible point. Near
// objects remain crisp while far ridges separate instead of stacking flat.
float layer=exp2(-max(0.,.59*W.z+.41*CameraWS.z*.01)*.00232);
float lowHaze=.79+.62*layer;
float3 scatter=1.-exp2(-float3(.91,1.,1.095)*max(0.,D-28.)*(.00014+.000000015*D)*lowHaze);
haze+=float3(.056,.054,.05)*smoothstep(430.,2900.,D)*layer;
float boundary=smoothstep(7500.,13900.,D);
float3 distantRim=lerp(float3(.035,.096,.169),rim+.215*glow*S,exp(min(0.,-E.z)*12.));
haze=lerp(haze,distantRim,boundary);
scatter=lerp(scatter,1.,boundary);
"""
world=world+["AircraftAnchor","AircraftZoom","AircraftMask"]
vehicle_world=world
selfShadow="""
// Reconstruct the height projected toward the sun, relative to the hull
// centre. Decode each sample separately before filtering binary visibility.
float2 hullUV=(tile-AircraftAnchor.xy)*AircraftZoom+.5;
float hullHeight=W.z-AircraftAnchor.z;
if(AircraftZoom>.0001 && abs(hullHeight)<21. && min(hullUV.x,hullUV.y)>.005 && max(hullUV.x,hullUV.y)<.995) {
    float2 gridPoint=hullUV*256.-.5;
    float2 fracPart=frac(gridPoint);
    float2 sampleUV=(floor(gridPoint)+.5)/256.;
    float2 decodeHull=float2(255./256.,255.);
    float4 layerZ;
    layerZ.x=dot(Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,sampleUV,0.).rg,decodeHull);
    layerZ.y=dot(Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,sampleUV+float2(1.,0.)/256.,0.).rg,decodeHull);
    layerZ.z=dot(Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,sampleUV+float2(0.,1.)/256.,0.).rg,decodeHull);
    layerZ.w=dot(Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,sampleUV+1./256.,0.).rg,decodeHull);
    float shellBias=.051+.00177/(AircraftZoom*max(.23,NL));
    float4 blockedHull=smoothstep(shellBias,shellBias+.093,layerZ-32.-hullHeight);
    float2 rowHull=lerp(blockedHull.xz,blockedHull.yw,fracPart.x);
    float occluded=lerp(rowHull.x,rowHull.y,fracPart.y);
    shadow=max(shadow,.94*occluded);
}
"""
vehicle_surface=surface.replace("float exposureSun=",selfShadow+"float exposureSun=")
casting="""
float2 deltaCast=(tile-AircraftAnchor.xy)*AircraftZoom;
float dz=AircraftAnchor.z-W.z;
if(AircraftZoom>.0001 && dz>-.5 && dz<181. && max(abs(deltaCast.x),abs(deltaCast.y))<.499){
    float2 locCast=deltaCast+.5;
    float penumbra=.0016+min(120.,max(0.,dz))*.0038*AircraftZoom;
    float shadeCast=Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,locCast,0.).a*.28;
    shadeCast+=Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,locCast+float2(.94,.37)*penumbra,0.).a*.18;
    shadeCast+=Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,locCast-float2(.94,.37)*penumbra,0.).a*.18;
    shadeCast+=Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,locCast+float2(.37,-.94)*penumbra,0.).a*.18;
    shadeCast+=Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,locCast-float2(.37,-.94)*penumbra,0.).a*.18;
    shadow=max(shadow,shadeCast*(1.-smoothstep(35.,180.,dz))*smoothstep(-.5,.45,dz));
}
"""
surface=surface.replace("float exposureSun=",casting+"float exposureSun=")
end="""
// Combat light is a short, bounded irradiance term, not camera exposure.
// Carry only two sources in a single view. No stale light after a menu cut.
if(Watts.x+Watts.y>.001) {
    float3 flashA=SparkA.xyz-W,flashB=SparkB.xyz-W;
    float ra=dot(flashA,flashA)+.25,rb=dot(flashB,flashB)+.25;
    float da=saturate(dot(N,flashA)*rsqrt(ra)),db=saturate(dot(N,flashB)*rsqrt(rb));
    float irradiance=(.06+.94*da)*Watts.x/(ra+.25)+(.06+.94*db)*Watts.y/(rb+.25);
    float3 specA=normalize(E+flashA*rsqrt(ra));
    float3 specB=normalize(E+flashB*rsqrt(rb));
    float shine=Watts.x*pow(saturate(dot(specA,N)),24.)/ra+Watts.y*pow(saturate(dot(specB,N)),24.)/rb;
    rgb+=float3(1.,.422,.131)*((.055+.45*min(rgb,1.1))*min(15.,irradiance)+.16*min(12.,shine));
}
return max(0.,lerp(rgb,haze,scatter));
"""
sky=sun+"""
float3 d=-E;
float v=saturate(d.z);
float3 oceanRim=float3(.035,.096,.169);
float3 zenith=lerp(float3(.076,.185,.31),float3(.024,.067,.128),smoothstep(.16,1.,v));
float3 rgb=lerp(rim,zenith,1.-exp2(-v*8.1));
float2 loc=CameraWS.xy*.00000019-float2(.000125,.000071)*Clock;
float3 w=normalize(float3(d.xy+v*loc,d.z));
// Equirectangular hemisphere. At zenith the azimuth is undefined; pin the
// final pole to a common sample rather than stretching an entire mip row.
float poleRadius=length(w.xy);
float2 safeXY=poleRadius>1.e-5?w.xy:float2(1.,0.);
float2 uv=float2(atan2(safeXY.y,safeXY.x)*.159154943,atan2(max(0.,w.z),max(poleRadius,1.e-6))*.63661977);
uv.y=clamp(uv.y,.00055,.99945);
float2 mx=ddx(uv),my=ddy(uv);
mx.x-=round(mx.x);my.x-=round(my.x);
float4 cloud=Texture2DSampleGrad(Cumulus,CumulusSampler,uv,mx,my);
if(poleRadius<.026){
    float4 zenithCloud=Texture2DSampleLevel(Cumulus,CumulusSampler,float2(.5,.998),1.);
    cloud=lerp(zenithCloud,cloud,smoothstep(.002,.026,poleRadius));
}
cloud*=smoothstep(.006,.07,v);
float halo=.155*glow+.83*pow(lightAngle,202.)+1.93*pow(lightAngle,2353.);
rgb+=halo*S;
float sunDisc=smoothstep(.99995,.999976,lightAngle)*7.;
rgb+=sunDisc*S;
rgb=lerp(rgb,float3(.71,.855,1.09)+S*.58*glow,pow(cloud.w,2.)*.18*smoothstep(0.,.20,v));
float alpha=cloud.r;
float3 scatter=alpha*float3(.101,.147,.215)+cloud.b*float3(.35,.39,.43);
scatter+=cloud.g*(float3(1.13,1.021,.892)+S*(.93*glow+halo));
scatter+=pow(1.-alpha,2.)*alpha*float3(.54,.659,.73);
scatter+=alpha*float3(.083,.092,.107)*saturate(1.4-v);
float air=smoothstep(.0,.29,v);
rgb=lerp(rgb,rgb*(1.-alpha)+scatter,.59+.41*air);
rgb=lerp(rgb,rim*(.95+.23*glow),.31*exp(-v*12.));
rgb=lerp(oceanRim,rgb,exp(min(0.,d.z)*12.));
return max(0.,rgb);
"""
shader("Sky",["Eye","CameraWS","Clock","Cumulus"],sky)

# Terrain weights in R/G/B/A are grass, granite, snow and beach.
# UV.x is the baked sun occlusion of this vertex. UV.y breaks up biome edges.
land="""
float4 s=Texture2DSample(Slope,SlopeSampler,W.xy/1469.+float2(.209,.752));
float4 p=Texture2DSample(Slope,SlopeSampler,(W.xy*.78+float2(-W.y,W.x)*.53+W.z*float2(.14,.15))/253.);
float4 m=lerp(s,p,.45);
float2 t=W.xy+W.z*float2(.137,.27);
float2 a=t/46.+float2(.51,.41);
float nearFine=1.-smoothstep(110.,621.,D);
float4 turf=Texture2DSample(Meadow,MeadowSampler,a);
float4 turfAgainst=Texture2DSample(Meadow,MeadowSampler,(t.yx+float2(-t.x*.35,t.y*.35))/173.);
float4 snow=Texture2DSample(Drift,DriftSampler,t/51.);
float4 rockZ=Texture2DSample(Granite,GraniteSampler,t/107.);
float4 rockX=Texture2DSample(Granite,GraniteSampler,float2(W.y,W.z+.21*W.y)/105.+.34);
float4 rockY=Texture2DSample(Granite,GraniteSampler,float2(-W.x,W.z-.16*W.x)/97.+.23);
float3 basis=N*N;basis*=basis;basis/=max(.0001,dot(basis,float3(1.,1.,1.)));
float4 rock=rockX*basis.x+rockY*basis.y+rockZ*basis.z;
float4 rockMacro=Texture2DSample(Granite,GraniteSampler,(W.xy+float2(.41,.81)*W.z)/468.);
float2 flow=float2(W.x-.69*W.y,.62*W.x+W.y);
float4 slopeStone=Texture2DSample(Granite,GraniteSampler,
    (flow+float2(.18*W.z,-W.z*.94)+float2(m.r-.5,m.g-.5)*106.)/773.);
float4 cover=saturate(float4(Tint.rgb,Coverage));
// Wind-scoured rock protrudes through snow on steep, exposed faces.
float scour=.55*(1.-saturate(N.z))+.55*(p.g-.5)+.41*(s.b-.5)
    +.57*(slopeStone.b-.46)+.31*(rockMacro.a-.48);
float exposed=cover.z*.92*smoothstep(.13,.45,scour);
cover.y+=exposed;cover.z-=exposed;
float fresh=saturate(.55+.44*(p.b-.5)+.33*(m.a-.5)+.3*(UV.y-.5));
float4 rough=float4(turf.b,rock.b,snow.b,m.g);
float4 blend=cover*(.79+1.17*rough+.57*(s-.5));
float4 weights=max(0.,blend-.36*max(max(blend.x,blend.y),max(blend.z,blend.w)));
weights=weights/max(.001,dot(weights,float4(1.,1.,1.,1.)));
float3 granite=lerp(float3(.063,.077,.088),float3(.261,.248,.205),
    saturate(.53*rockMacro.a+.53*rock.a+.34*(m.r-.5)));
granite*=max(.135,.91+1.95*(rock.z-.5)+1.07*(rockMacro.b-.5)+1.42*(slopeStone.b-.50)+.57*(p.b-.46));
float3 grass=lerp(float3(.032,.081,.050),float3(.228,.218,.107),
    smoothstep(.267,.825,.46*s.r+.23*p.g+.155*turf.w+.165*turfAgainst.w));
grass=lerp(grass,float3(.235,.152,.059),smoothstep(.60,.88,.58*s.b+.42*p.a)*.41);
grass*=max(.18,1.02+1.38*(turf.z-.5)+.98*(turfAgainst.z-.5)+.63*(s.g-.5)+.51*(p.x-.5));
// Two world-space layers break up the meadow close to vehicle height.
float4 sod=Texture2DSample(Meadow,MeadowSampler,t.yx*.165+float2(.23,.68));
float4 seedHead=Texture2DSample(Meadow,MeadowSampler,(t+float2(-t.y,t.x)*.42)*.89);
float dry=smoothstep(.43,.72,.58*sod.w+.42*turf.b)*nearFine;
grass=lerp(grass,float3(.169,.135,.068),dry*.48);
grass*=max(.32,1.+((sod.b-.5)*1.35+(seedHead.b-.5)*1.47+(seedHead.a-.53)*.32)*nearFine);
float3 tundra=lerp(grass,granite,saturate(.62-fresh)*.97);
float3 ice=lerp(float3(.415,.548,.677),float3(.859,.894,.917),
                 saturate(.37+.74*(p.y-.5)+.35*s.z+.58*(snow.b-.5)));
ice*=clamp(1.+1.53*(slopeStone.b-.5)+.71*(rockMacro.a-.48),.53,1.22);
float3 sand=lerp(float3(.163,.158,.13),float3(.528,.408,.248),saturate(m.g+.62*(snow.b-.5)));
sand*=.63+.39*smoothstep(.3,3.7,W.z)+.26*(rock.b-.5);
// Broken bedding on the slopes, wind-dried grass on the exposed banks.
float cut=dot(W,float3(.118,-.074,.82))+7.8*(rockMacro.g-.5)+1.3*(slopeStone.a-.5);
float crack=1.-smoothstep(.04,.23,abs(frac(cut*.197)-.5));
float stratum=(.5+.5*sin(cut*.78+1.73*slopeStone.b))*(1.-smoothstep(260.,1880.,D));
float veins=crack*smoothstep(.27,.61,rockMacro.z)*(1.-smoothstep(110.,670.,D));
granite*=float3(.87,.906,.99)*(.84+.19*stratum-.25*veins);
float moisture=1.-smoothstep(.25,3.6,W.z+.86*(p.g-.5));
granite*=1.-.46*moisture;
tundra=lerp(tundra,float3(.084,.096,.061),.33)*float3(.88,.826,.93);
ice=lerp(ice,float3(.68,.72,.754),.17);
float3 albedo=weights.x*tundra+weights.y*granite+weights.z*ice+weights.w*sand;
float3 nc=float3(turf.rg-.5,0.)*.43+float3(turfAgainst.rg-.5,0.)*.29;
nc+=float3(.52*(sod.gr-.5)+.43*(seedHead.rg-.5),0.)*nearFine;
float3 nr=float3((rockZ.rg-.5)*basis.z,0.);
nr+=float3(0.,rockX.rg-.5)*basis.x+float3(.5-rockY.r,0.,rockY.g-.5)*basis.y;
nr=nr*1.19+float3(rockMacro.rg-.5,0.)*.78+float3(slopeStone.rg-.5,0.)*1.05;
float2 cliffMap=float2(W.x*.71+W.y*.54,W.z+.12*W.y-.17*W.x);
float4 grit=Texture2DSample(Granite,GraniteSampler,cliffMap*.145);
float4 faults=Texture2DSample(Granite,GraniteSampler,cliffMap*float2(.039,.078));
float fissures=smoothstep(.19,.60,grit.b*.45+faults.b*.55);
float nearRock=1.-smoothstep(119.,870.,D);
albedo*=1.+weights.y*nearRock*(.69*(grit.b-.5)+.86*(faults.g-.5)-.34*(1.-fissures));
nr+=float3(.64*(grit.r-.5),.56*(grit.g-.5),.44*(faults.r-.5))*nearRock;
float3 nd=weights.x*nc+weights.y*nr+float3(snow.rg-.5,0.)*(weights.z*.21+weights.w*.39);
float rockBlend=1.-.64*smoothstep(250.,1510.,D);
N=normalize(N+nd*rockBlend);
NL=saturate(dot(N,L));
float shade=min(clamp(UV.x,.125,1.),exposureSun);
float matt=lerp(.74,1.,smoothstep(.22,.68,s.x))*lerp(1.,.72,smoothstep(.57,.78,s.y));
float occlusion=lerp(.59,1.,smoothstep(.1,.68,rock.b*.49+rockMacro.a*.51));
float3 rgb=albedo*(bounce*(.64+.36*shade)*occlusion+1.89*S*NL*matt*shade);
rgb+=S*pow(saturate(dot(H,N)),67.)*.13*(weights.z+.43*weights.y+.95*moisture)*NL*shade;
rgb+=ice*weights.z*float3(.118,.15,.192)*(1.-NL);
rgb+=float3(.041,.043,.037)*weights.x*pow(lightAngle,3.)*shade;
""" + end
for stage in ["Ground","Cliff"]:
    # Smooth ground normals can face away at grazing angles. Orient them
    # toward the sky instead of flipping them as the aircraft moves past.
    geo=surface if stage=="Cliff" else surface.replace("dot(N,E)<0.","N.z<0.")
    shader(stage,world+["Tint","Coverage","UV","Granite","Meadow","Drift","Slope"],geo+land)

ocean=surface+"""
float2 pos=W.xy;
float nearfade=1.-smoothstep(255.,1660.,D);
float4 c=Texture2DSample(Tide,TideSampler,(pos+float2(-1.9,.89)*Clock)/261.);
float4 d=Texture2DSample(Tide,TideSampler,(pos.yx+float2(.75,-1.8)*Clock)/153.);
float4 s=Texture2DSample(Tide,TideSampler,(float2(pos.x-.3*pos.y,pos.y+.3*pos.x)-.65*Clock)/33.);
float4 a=Texture2DSample(Slope,SlopeSampler,pos/998.);
float2 B=(c.xy-.5)*.52+(d.yx-.5)*float2(.24,.39)+(s.xy-.5)*.273*nearfade;
float3 wave=normalize(float3(B*(.62+.38*nearfade),1.));
float3 dir=reflect(-E,wave);
float F=.025+.86*pow(1.-saturate(dot(E,wave)),4.3);
float3 deep=float3(.007,.032,.046);
float3 pool=float3(.018,.113,.121);
float shallow=saturate(Coverage);
float3 shore=lerp(pool,float3(.084,.212,.162),smoothstep(.49,.97,shallow));
float3 water=lerp(deep,shore,pow(shallow,.78));
water=water*(.91+.38*(a.x-.48)+1.22*(c.z-.55)+.46*(d.z-.53))+.036*pow(max(.01,Tint.rgb),2.2);
float3 reflection=lerp(float3(.427,.526,.594),float3(.062,.129,.20),smoothstep(.015,.61,dir.z));
float cloudsWater=.32+.56*smoothstep(.28,.82,a.r*.78+c.a*.22);
reflection=lerp(reflection,float3(.406,.441,.462),cloudsWater*(.4+.29*dir.z));
reflection*=.8+.2*exposureSun;
float spec=saturate(dot(H,wave));
float specFilter=1.-smoothstep(.03,.21,length(ddx(wave))+length(ddy(wave)));
float3 rgb=lerp(water*(.56+.44*exposureSun),reflection,F)+S*NL*exposureSun*
    (.074*pow(spec,42.)+.79*pow(spec,473.)+2.6*pow(spec,2570.)*nearfade*specFilter);
float crest=shallow-.036*c.a-.048*(d.z-.5)+.017*sin(25.*shallow-1.85*Clock);
float strip=smoothstep(.89,.977,crest)+.39*smoothstep(.81,.856,crest)*(1.-smoothstep(.86,.89,crest));
float broken=smoothstep(.26,.62,.44*s.a+.36*c.g+.2*d.r);
float foam=saturate(strip*(.49+.59*broken)+smoothstep(.692,.877,c.z)*smoothstep(.39,.77,d.a)*.22);
float breakers=smoothstep(.59,.9,shallow)*smoothstep(.43,.78,c.a*.5+.5*d.b);
rgb=lerp(rgb,float3(.674,.734,.705),saturate(foam+breakers*broken*.46))*(1.-.48*shadow);
N=wave;
""" + end
shader("Water",world+["Tint","Coverage","Clock","Tide","Slope"],ocean)

# Runway rubber streaks run along its own UV axes; geometric paint markings
# share the same lighting model as the control tower and navigation aids.
for stage,full in (("Runway",True),("Road",False)):
    paint=surface+"""
float4 grains=Texture2DSample(Asphalt,AsphaltSampler,W.xy*.087);
float4 seam=Texture2DSample(Asphalt,AsphaltSampler,W.yx*.021);
float offset=abs(UV.x-.5);
float scuff=1.;
// Fade subpixel lane paint into the road. Geometry uses world metres,
// including the pre-existing narrow yellow dashes and white shoulders.
float stripeGain=1.-.33*smoothstep(210.,1060.,D)*smoothstep(.45,.84,Tint.r);
"""
    if full:
        paint+="""
float4 rubber=Texture2DSample(Asphalt,AsphaltSampler,float2(UV.y*.0027,UV.x*3.3));
float trail=1.-smoothstep(.009,.106,abs(offset-.079));
scuff*=1.-.46*trail*smoothstep(.16,.71,rubber.w);
scuff*=1.-.066*(1.-smoothstep(.0,.062,abs(frac(UV.y/9.)-.5)));
"""
    paint+="""
float3 bitumen=pow(max(Tint.rgb,.002),2.2)*stripeGain;
float detail=max(.32,1.+.825*(grains.b-.5)+.45*(seam.b-.51)+.17*(seam.a-.5));
float4 aggregate=Texture2DSample(Asphalt,AsphaltSampler,W.yx*.724);
float nearRoad=1.-smoothstep(21.,172.,D);
float variation=1.+(aggregate.b-.5)*nearRoad*.94+.37*(seam.r-.5);
float wet=smoothstep(.38,.74,seam.b*.64+grains.a*.36)*(1.-smoothstep(55.,410.,D));
float3 rgb=bitumen*detail*scuff*(key+bounce)*variation*(.865-.19*wet);
N=normalize(N+float3(grains.rg-.5,0.)*.19+.32*nearRoad*float3(aggregate.rg-.5,0.));
rgb+=S*NL*(.029+.16*wet)*pow(saturate(dot(H,N)),44.)*exposureSun;
rgb+=float3(.065,.076,.085)*(.32+wet)*pow(1.-NV,4.);
"""+end
    shader(stage,world+["UV","Tint","Asphalt"],paint)
# A world-space mask carves twig gaps near the camera. Haze and texture
# mipmaps gradually restore a contiguous crown at long viewing distances.
crownMask="""
float3 twigPoint=PositionWS.xyz*.01;
float twigDist=length(PositionWS.xyz-CameraWS.xyz)*.01;
float2 twigCoord=float2(twigPoint.x+.736*twigPoint.y,twigPoint.z+.17*twigPoint.y-.122*twigPoint.x);
float4 tuft=Texture2DSample(Meadow,MeadowSampler,twigCoord*.172);
float4 bud=Texture2DSample(Meadow,MeadowSampler,(twigCoord.yx+twigCoord*.37)*.72);
float tipZone=1.-smoothstep(.07,.42,UV.y);
float clipped=.38*tuft.b+.30*bud.b+.14*tuft.r+.18*bud.a;
float leafMask=smoothstep(.359,.61,clipped+.095*(1.-tipZone));
float opacityMask=lerp(leafMask,1.,smoothstep(78.,370.,twigDist));
return UV.x<-.49?1.:opacityMask;
"""
for stage in ("Scenery","Metal","Trees"):
    local=surface+"""
float2 uv=W.xy+W.z*float2(.31,.72);
float4 grain=Texture2DSample(Asphalt,AsphaltSampler,uv/9.);
float3 pigment=pow(max(.005,Tint.rgb),2.2);
float4 coarse=Texture2DSample(Asphalt,AsphaltSampler,uv*.026);
float rain=Texture2DSample(Asphalt,AsphaltSampler,float2(W.x+W.y*.83,W.z*.148)/3.7).b;
float stain=.45*(coarse.b-.46)+.82*(rain-.5)+.51*(grain.b-.49);
float3 patina=lerp(pigment,float3(dot(pigment,float3(.26,.59,.15)),dot(pigment,float3(.26,.59,.15)),dot(pigment,float3(.26,.59,.15))),.16);
float3 rgb=patina*(key+bounce)*max(.32,.878+stain);
rgb*=1.-.26*smoothstep(.68,.85,grain.a)*smoothstep(.27,.66,coarse.g);
N=normalize(N+.14*float3(grain.rg-.5,0.));
"""
    if stage=="Metal":
        # Local UVs on interior surfaces stay fixed to the airframe.
        # Never project pavement or ground seams onto a moving switch panel.
        local=local.replace("float2 uv=W.xy+W.z*float2(.31,.72);", """
bool inCabin=UV.x<-.5;
float2 instrumentUV=UV.xy+float2(2.,0.);
float2 uv=inCabin?instrumentUV*64.:W.xy+W.z*float2(.31,.72);""")
        local+="""
float seam=(1.-smoothstep(0.,.032,abs(frac((W.y+W.x)*1.14)-.5)))*(1.-smoothstep(48.,175.,D));
float3 refl=reflect(-E,N);
float3 skyColor=lerp(float3(.082,.092,.091),float3(.427,.55,.618),smoothstep(-.12,.38,refl.z));
rgb=rgb*(1.-.078*seam)+skyColor*(.029+.225*pow(1.-NV,4.));
rgb+=S*pow(saturate(dot(H,N)),132.)*.72*NL*exposureSun;
if(inCabin){
    // Matte enamel, satin fasteners and a cool, soft canopy reflection.
    float3 shell=normalize(Axis.xyz);
    shell*=dot(shell,E)<0.?-1.:1.;
    float3 coatN=normalize(shell+float3(grain.rg-.5,0.)*.048);
    float3 coatR=reflect(-E,coatN);
    float glossBand=smoothstep(.15,.55,Tint.r);
    float edge=pow(1.-saturate(dot(shell,E)),3.);
    float brushed=1.+.32*(grain.g-.5)+.10*(grain.a-.5);
    float window=smoothstep(-.4,.65,coatR.z);
    float peel=pow(saturate(dot(coatN,H)),34.+56.*glossBand);
    float3 ambient=lerp(float3(.201,.231,.268),float3(.465,.58,.679),.5+.5*shell.z);
    rgb=pigment*brushed*(ambient+.61*key)+float3(.0026,.0042,.0053);
    rgb+=float3(.56,.76,.88)*(.002+.013*glossBand+.033*edge)*window;
    rgb+=S*(.061+.127*glossBand)*peel*NL*exposureSun;
}
"""
    elif stage=="Trees":
        local+="""
float4 leaf=Texture2DSample(Meadow,MeadowSampler,uv/21.);
float branch=.84+.64*(leaf.r-.35)+.5*(leaf.b-.52);
float sunThrough=pow(lightAngle,3.)*(.29+.58*saturate(-dot(L,N)));
float4 scatterLeaf=Texture2DSample(Meadow,MeadowSampler,uv*.94);
float needleOcclusion=saturate(.25+.63*scatterLeaf.b+.38*grain.a);
float4 clump=Texture2DSample(Meadow,MeadowSampler,float2(W.x+W.y*.797,W.z+.25*W.y)/4.6);
float densityLeaf=clamp(.54+1.62*(clump.b-.44)+1.27*(scatterLeaf.b-.45),.29,1.34);
float needle=(.72+.36*needleOcclusion+.27*(leaf.w-.5))*(.64+.51*densityLeaf);
float3 foliage=lerp(pigment,float3(.044,.071,.039),.49)*float3(.94,.79,.84);
foliage=lerp(foliage,float3(.16,.128,.084),smoothstep(.65,.91,leaf.a)*.38);
foliage*=lerp(float3(.69,.77,.81),float3(1.16,1.094,.94),smoothstep(.32,.69,clump.a));
if(UV.x<-.49)foliage=patina*float3(.64,.66,.64);
rgb=foliage*branch*needle*(.72*key+.87*bounce+sunThrough*float3(.91,.88,.51));
"""
    else:
        local+="""
float smoothPane=1.-smoothstep(.012,.041,max(pigment.r,max(pigment.g,pigment.b)));
// Damp facade footings and faint precast seams run in gravity space.
float wall=1.-smoothstep(.31,.92,abs(N.z));
float2 courses=float2((W.x-W.y*.141)*abs(N.y)+(W.y+W.x*.141)*abs(N.x),W.z);
float4 runOff=Texture2DSample(Asphalt,AsphaltSampler,courses*float2(.31,.025));
float2 joint=abs(frac(courses/float2(4.2,3.12))-.5);
float seamDark=1.-smoothstep(.0015,.009,min(joint.x,joint.y));
float closeWall=(1.-smoothstep(51.,347.,D))*wall*(1.-smoothPane);
float sediment=1.-smoothstep(18.4,22.6,W.z+coarse.r);
rgb*=1.-closeWall*(.23*seamDark+.29*sediment+.54*(.48-runOff.b));
rgb*=1.-.054*smoothstep(78.,400.,D);

float3 paneDir=reflect(-E,N);
float3 pane=lerp(float3(.017,.026,.027),float3(.19,.257,.302),smoothstep(-.17,.22,paneDir.z));
rgb+=S*.029*NL*pow(saturate(dot(N,H)),56.)*exposureSun+smoothPane*pane*(.139+.38*pow(1.-NV,3.));
"""
    if stage=="Trees":
        shader(stage,world+["Tint","Asphalt","UV","Meadow"],local+end,
               (["PositionWS","CameraWS","UV","Meadow"],crownMask))
    else:
        shader(stage,world+["Tint","Asphalt"]+(["UV"] if stage=="Metal" else []),local+end)
# Multi-direction diffuse visibility from BakeVisibility, independent of the
# moving sun and the engine's screen-space passes. Vehicle base colour is sRGB
# on disk, so the sampler has already converted it to linear reflectance.
hull="""
float3 albedo=clamp(Paint.rgb,.003,1.);
float visibility=saturate(Tint.r);
float crevice=saturate(Tint.g);
float ao=lerp(.43,1.,sqrt(visibility))*(.78+.22*crevice);
float3 R=reflect(-E,N);
float NH=saturate(dot(H,N));
float VH=saturate(dot(E,H));
float roughness=clamp(.83-.48*gloss+.063*(1.-crevice),.255,.94);
float r2=roughness*roughness;
float r4=r2*r2;
float ggx=NH*NH*(r4-1.)+1.;
float ndf=r4/(3.14159265*ggx*ggx+.00001);
float smith=(roughness+1.)*(roughness+1.)*.125;
float mask=.25/max(.002,(NL*(1.-smith)+smith)*(NV*(1.-smith)+smith));
float3 F0=lerp(float3(.031,.034,.036),albedo,smoothstep(.76,1.05,gloss)*.35);
float3 fresnel=F0+(1.-F0)*pow(1.-VH,5.);
float3 directSpec=min(float3(3.8,3.8,3.8),fresnel*ndf*mask*3.14159265);
float skyPart=smoothstep(-.14,.35,R.z);
float3 horizonEnv=lerp(float3(.094,.103,.093),float3(.42,.535,.638),skyPart);
float3 skyColor=lerp(horizonEnv,float3(.161,.236,.303),smoothstep(.24,.88,R.z));
float3 reflected=skyColor*(F0+(.62-F0)*pow(1.-NV,5.));
float tintLight=lerp(.63,1.,smoothstep(.02,.74,visibility));
float3 indirect=1.19*bounce*ao+float3(.093,.083,.064)*saturate(.5-.8*N.z)*crevice;
float3 rgb=albedo*(indirect+(1.-fresnel)*key*tintLight);
rgb+=key*directSpec*tintLight+reflected*(1.15-.68*roughness)*ao;
rgb+=S*.034*pow(1.-NV,2.)*exposureSun*crevice;
// The hangar uses the second (inactive) lamp lane as a presentation flag.
// Broad overhead and edge reflections move across panels as the camera
// orbits. The free-flight exposure, sky, guns and cockpit stay untouched.
if(Watts.y<-.5){
    // Broad key over the leading edge, cool reflection over the opposite
    // shoulder. Preserve the occlusion baked into rivets and air intakes.
    float3 soft=normalize(float3(.62,.67,.79));
    float fill=.18+.76*saturate(dot(soft,N))+.24*saturate(dot(E,N));
    float horizonBand=exp(-abs(R.z-.33)*8.);
    float softBox=pow(saturate(dot(R,normalize(float3(-.71,-.48,.6)))),6.);
    float rail=pow(saturate(dot(R,normalize(float3(.76,-.47,.48)))),13.);
    float3 rack=normalize(float3(-.56,.84,.4));
    float rackLight=pow(saturate(dot(N,rack)),3.);
    float lip=smoothstep(.34,.91,visibility)*pow(1.-NV,2.3);
    float strip=exp(-abs(dot(R,normalize(float3(.247,.57,.806)))-.78)*33.);
    float tone=dot(albedo,float3(.21,.715,.075));
    float finishMask=lerp(.51,1.,smoothstep(.017,.16,tone));
    float3 paintTone=albedo*(.77+.3*smoothstep(.075,.53,tone));
    rgb*=float3(.76,.807,.872)*(.89+.132*crevice);
    rgb+=ao*paintTone*(float3(.88,1.07,1.25)*fill+float3(.71,.99,1.24)*rackLight);
    rgb+=ao*finishMask*(.18+.72*gloss)*(.145*softBox*float3(1.,.95,.83)
        +.164*rail*float3(.53,.86,1.)+.06*horizonBand*float3(.84,.94,.98)
        +.065*strip*float3(.53,.84,1.));
    rgb+=float3(.051,.107,.127)*lip*finishMask;
}
float carbon=saturate(1.-Tint.b);
rgb=lerp(rgb,float3(.009,.007,.005)+rgb*.12,smoothstep(.0,.78,carbon));
rgb+=float3(.24,.045,.004)*pow(carbon,5.);
"""
shader("Hull",vehicle_world+["Paint","Tint"],vehicle_surface+"float gloss=.515;\n"+hull+end)
shader("Alloy",vehicle_world+["Paint","Bump","Finish","UV","Tint"],vehicle_surface+"""
// Cotangent frame from actual texture derivatives. The old world-up
// cross-product swapped tangents when the aircraft rolled past |Nz|=.96.
float3 pxW=ddx(W),pyW=ddy(W);
float2 uvDX=ddx(UV.xy),uvDY=ddy(UV.xy);
float3 vA=cross(pyW,N),vB=cross(N,pxW);
float3 tanU=vA*uvDX.x+vB*uvDY.x;
float3 tanV=vA*uvDX.y+vB*uvDY.y;
float len2=max(dot(tanU,tanU),dot(tanV,tanV));
float2 perturb=Bump.rg*2.-1.;
float3 perturbation=(tanU*perturb.x+tanV*perturb.y)*rsqrt(max(len2,1.e-12));
N=normalize(N+.61*perturbation*(1.-smoothstep(50.,325.,D)));
NL=saturate(dot(N,L));
NV=saturate(dot(N,E));
key=1.89*S*NL*exposureSun;
float gloss=clamp(.4+.82*Finish.r,.35,1.05);
"""+hull+end)
shader("Screen",["Paint","Eye","Axis","Tint"],"""
float3 sight=normalize(Eye.xyz);
float3 lens=normalize(Axis.xyz);
float3 reflection=reflect(-sight,lens);
float fres=pow(1.-saturate(abs(dot(sight,lens))),3.);
float sky=smoothstep(-.21,.54,reflection.z);
float glass=.0024+.005*sky+.019*fres;
float3 glowScreen=Paint.rgb*float3(.82,.925,.94)*(.018+.77*saturate(Tint.r));
return glowScreen+float3(.44,.66,.76)*glass;
""")
shader("Glass",["Eye","Axis"],sun+"""
float3 R=reflect(-E,normalize(Axis.xyz));
float3 env=lerp(float3(.014,.022,.019),float3(.214,.282,.332),smoothstep(-.19,.12,R.z));
env=lerp(env,float3(.046,.081,.113),smoothstep(.13,.7,R.z));
float angle=saturate(abs(dot(normalize(Axis.xyz),E)));
float film=pow(1.-angle,3.);
env*=float3(.9,.992,.999)+film*float3(.33,.16,.04);
return env+pow(saturate(dot(R,L)),352.)*S*2.76;
""",(["Eye","Axis"],"return .26+.68*pow(1.-saturate(abs(dot(Eye.xyz,Axis.xyz))),2.);"))
# The undistorted coverage of a solid ribbon stays at (.5,.5). Turbulent
# gas lives in a separate UV range. The sampled density moves with each
# parcel, avoiding the frozen screen-space noise of a post-process overlay.
fxMask="""
float opacity=Coverage;
if(UV.x<.45) {
    float2 disc=float2(UV.x*5.-1.,UV.y*2.-1.);
    opacity*=pow(saturate(1.-dot(disc,disc)),1.62);
}else if(UV.x>.55) {
    float2 p=float2((UV.x-.6)*5.-1.,UV.y*2.-1.);
    float2 q=p*.17+float2(.616,.23);
    float4 eddy=Texture2DSample(Slope,SlopeSampler,q);
    float2 curl=(eddy.rg-.5)*.29;
    float4 billow=Texture2DSample(Drift,DriftSampler,q*1.74+curl*.25);
    float detail=Texture2DSample(Slope,SlopeSampler,q*5.21+curl*.41).b;
    float density=.46*eddy.b+.29*billow.a+.13*billow.b+.12*detail;
    float envelope=saturate(1.-dot(p+curl,p+curl));
    opacity*=smoothstep(.0,.25,envelope)*smoothstep(.26,.79,density+.41*envelope-.16);
}
return saturate(opacity);
"""
for category,gain,additive in [("Flame",3.92,True),("Vapor",1.18,False)]:
    light="""
float variation=1.;
if(UV.x>.55){
    float2 sampleCoord=float2((UV.x-.6)*2.5,UV.y);
    float4 detailField=Texture2DSample(Slope,SlopeSampler,sampleCoord*.46+.22);
    float gradient=detailField.r*.39+detailField.g*.31+detailField.b*.3;
    variation=clamp(.14+1.37*gradient+.36*(1.-UV.y),.15,1.74);
}
return pow(max(Tint.rgb,.0001),2.2)*variation*"""+str(gain)+";"
    pins=["UV","Coverage","Slope","Drift"]
    mask=fxMask
    if category=="Vapor":
        # The landing emitter explicitly selects OSM_GreenChannel.
        pins.append("Drop936Dust")
        mask=fxMask.replace("if(UV.x<.45)", """
if(UV.x < -1.5){
    opacity*=Texture2DSample(Drop936Dust,Drop936DustSampler,UV+float2(3.,0.)).g;
}else if(UV.x<.45)""")
    shader(category,["Tint","UV","Slope"],light,(pins,mask),additive)
shader("Shell",["Tint","UV","Axis","Eye","PositionWS","Drop936Color","Drop936Normal","Drop936MRA"],"""
float3 colour=pow(max(Tint.rgb,.0001),2.2)*1.2;
if(UV.x < -1.5) {
    // The display sentinel in DeliveryRig shifts the 936 fabric U by -3.
    // Only the three canopies use this domain. Other effects retain Tint.
    float2 st=UV+float2(3.,0.);
    float3 cloth=Texture2DSample(Drop936Color,Drop936ColorSampler,st).rgb;
    float2 slope=Texture2DSample(Drop936Normal,Drop936NormalSampler,st).rg*2.-1.;
    float3 mra=Texture2DSample(Drop936MRA,Drop936MRASampler,st).rgb;
    // Recover the local weave directions after skeletal animation. Keep
    // mirrored UV islands and fall back to the smooth normal at tiny seams.
    float3 n=normalize(Axis.xyz);
    float3 dp=ddx(PositionWS.xyz),dq=ddy(PositionWS.xyz);
    float2 a=ddx(st),b=ddy(st);
    float hand=(a.x*b.y-b.x*a.y)<0.?-1.:1.;
    float3 t=(dp*b.y-dq*a.y)*hand;
    float3 v=(dq*a.x-dp*b.x)*hand;
    t-=n*dot(n,t);
    t*=rsqrt(max(1.e-16,dot(t,t)));
    v-=n*dot(n,v)+t*dot(t,v);
    v*=rsqrt(max(1.e-16,dot(v,v)));
    float3 face=normalize(t*slope.x+v*slope.y+n*sqrt(max(.001,1.-dot(slope,slope))));
    float3 e=normalize(Eye.xyz);
    float3 sun=normalize(float3(.47,.58,.67));
    float upper=smoothstep(-.14,.09,dot(n,e));
    float exposure=.68+.42*saturate(dot(face,sun))+.07*face.z;
    float shade=lerp(.68,1.,mra.b);
    colour=cloth*pow(max(.01,exposure),2.2)*1.2*shade;
    float3 halfLight=normalize(sun+e);
    float sheen=pow(saturate(dot(face,halfLight)),lerp(66.,9.,mra.g));
    colour+=lerp(float3(.028,.028,.028),cloth,mra.r)*sheen*(1.-mra.g);
    colour*=lerp(float3(.44,.47,.51),float3(1.,1.,1.),upper);
}
return colour;
""")
shader("Gauge",["Tint"],"return float3(2.,0.,1.9)+Tint.rgb*.00001;")

# Airshift maintenance hangar. Position and finish are supplied by Sim/Showroom.h.
shader("Showroom",["PositionWS","Eye","Axis","Tint","UV","Asphalt","AircraftMask","AircraftZoom","AircraftAnchor"],"""
float3 ws=PositionWS.xyz*.01;
float3 q=ws-float3(0.,0.,256.);
float3 n=normalize(Axis.xyz);
float3 eye=normalize(Eye.xyz);
float3 p=float3(dot(q.xy,float2(.72,.69397406)),dot(q.xy,float2(-.69397406,.72)),q.z);
float3 v=float3(dot(eye.xy,float2(.72,.69397406)),dot(eye.xy,float2(-.69397406,.72)),eye.z);
float3 unitN=float3(dot(n.xy,float2(.72,.69397406)),dot(n.xy,float2(-.69397406,.72)),n.z);
unitN*=dot(unitN,v)<0.?-1.:1.;
float3 tint=pow(max(Tint.rgb,.003),2.2);
float3 sheen=float3(.81,.95,1.08);
float2 planar=p.xy+float2(p.z*.31,p.z*.67);
float4 rough=Texture2DSample(Asphalt,AsphaltSampler,planar*.068);
float4 grain=Texture2DSample(Asphalt,AsphaltSampler,planar*.39);
float grit=(rough.b-.52)*.69+(grain.a-.48)*.33;
float eyeN=saturate(dot(unitN,v));
float3 reflection=reflect(-v,unitN);
float3 dir=normalize(float3(-.7,.71,.24));
float daylight=exp(-.0018*((p.x+31.)*(p.x+31.)+(p.y-18.)*(p.y-18.)));
float lampFall=exp(-.15*abs(p.z-5.5));
float backlight=.2+.44*saturate(dot(unitN,normalize(float3(.59,-.16,.97))));
float hallLight=(backlight+.23*lampFall)*.71;
float bay=abs(frac((p.y-2.4)/10.+.5)-.5)*10.;
float bayDistance=abs(p.x+35.);
float overDoor=abs(p.y+7.6);
float roller=max(1.-smoothstep(3.9,5.,abs(p.y+17.6)),1.-smoothstep(3.9,5.,abs(p.y+37.6)));
float rail=lerp(4.54,7.66,max(roller,1.-smoothstep(4.1,5.2,overDoor)));
float fromLight=length(float3(bayDistance*.68,max(0.,bay-2.42),p.z-rail));
fromLight=max(fromLight,max(0.,p.y-5.4));
float hot=exp(-1.72*fromLight);
float scatter=.78*exp(-.44*fromLight);
float reflectedDoor=exp(-.47*abs(p.x+34.7))*smoothstep(.5,7.,p.z)*(1.-smoothstep(8.,9.7,p.z));
float rearRib=abs(frac(p.y/9.)-.5)*9.;
float endRib=abs(frac(p.x*.1)-.5)*10.;
float rearRow=exp(-1.31*length(float3(p.x-41.18,max(0.,rearRib-3.14),p.z-9.1)));
float endRow=exp(-1.16*length(float3(abs(p.y)-51.49,max(0.,endRib-3.11),p.z-5.62)));
float otherLights=rearRow*(1.-smoothstep(44.,46.,abs(p.y)))+endRow*(1.-smoothstep(34.,36.,abs(p.x-5.)));
float3 fleck=float3(.48,.70,.91)*(.24*hot+.065*scatter+.027*reflectedDoor+.11*otherLights);
float3 result=tint*(hallLight*float3(.88,.96,1.06)+(.26+1.26*saturate(dot(unitN,dir)))*daylight);
result+=sheen*pow(saturate(dot(reflection,dir)),13.)*.078;
result+=float3(.052,.065,.076)*pow(1.-eyeN,3.);
result*=1.+grit*.39;
result+=fleck;
result*=.78+.22*(1.-smoothstep(.078,.48,abs(p.z-4.5))*smoothstep(2.,6.,bay));
float sideDoor=exp(-.21*length(float2(p.x+35.,p.y-7.64)));
result+=float3(.127,.167,.191)*sideDoor*smoothstep(0.,2.1,p.z);
float seamAA=clamp(length(fwidth(p.xy)),.005,.148);
float radial=length(p.xy);
if(UV.x> .5 && UV.x<1.5){
    // Waxed concrete, arch light reflected at grazing incidence and the
    // reflected strip above the open doors. Broken white deck markings are
    // filtered in projected pixel width, including at 960 x 540.
    float2 joint=abs(frac(p.xy/4.+.5)-.5)*4.;
    float jointFade=(1.-smoothstep(.004,.012+seamAA,min(joint.x,joint.y)))*.23;
    float jointAO=.94+.06*smoothstep(.001,.075,min(joint.x,joint.y));
    float3 epoxy=tint*(1.+grit*.43+(.47-rough.a)*.13)*jointAO*(1.-jointFade);
    if(UV.y>1.){
        float gap=UV.y-radial;
        float stop=abs(frac(atan2(p.y,p.x)*1.27323954+.5)-.5);
        float stencil=(1.-smoothstep(.024,.043+seamAA*.75,abs(gap-.61)))*smoothstep(.053,.075,stop);
        float amberLine=1.-smoothstep(.012,.021+seamAA*.44,abs(gap-.37));
        float paintWear=smoothstep(.16,.45,rough.b*.39+grain.b*.61);
        epoxy=lerp(epoxy,float3(.69,.77,.8),stencil*paintWear*.35);
        epoxy=lerp(epoxy,float3(.87,.49,.081),amberLine*paintWear*.62);
        epoxy*=1.-.23*(1.-smoothstep(.01,.056+seamAA,abs(gap-.82)));
    }else if(p.z<.05){
        float distanceToLine=min(abs(abs(p.y)-21.),abs(abs(p.x)-22.));
        float white=(1.-smoothstep(.045,.062+seamAA,distanceToLine));
        float yellow=(1.-smoothstep(.021,.032+seamAA,abs(abs(p.y-20.)-1.72)))*smoothstep(19.,23.,-p.x);
        epoxy=lerp(epoxy,float3(.42,.48,.52),white*.77);
        epoxy=lerp(epoxy,float3(.74,.39,.06),yellow*.69);
    }
    float3 bounce=epoxy*(.54+.39*daylight+.295*exp(-radial*.09));
    float3 refl=reflect(-v,normalize(float3((grain.rg-.5)*.033+(rough.rg-.5)*.041,1.)));
    float2 ceiling=p.xy+refl.xy*14.17/max(.045,refl.z);
    float2 band=abs(frac((ceiling-float2(-33.53,0.))/float2(10.,13.)+.5)-.5)*float2(10.,13.);
    float strips=exp(-.77*band.x*band.x)*(1.-smoothstep(2.1,4.9,band.y));
    strips*=smoothstep(.12,.5,refl.z)*.46;
    float windowY=p.y+refl.y*(36.+p.x)/max(.01,-refl.x);
    float windowZ=refl.z*(36.+p.x)/max(.01,-refl.x);
    float portal=smoothstep(1.,13.,windowY)*(1.-smoothstep(29.,38.,windowY))*(1.-smoothstep(7.,20.,windowZ));
    float glossy=.63+.29*rough.a+.17*grain.b;
    float sideWindow=abs(frac((windowY-2.4)/10.+.5)-.5)*10.;
    float reflectBay=smoothstep(.03,.56,-refl.x)*(1.-smoothstep(3.3,5.,sideWindow));
    float reflectedGlass=reflectBay*(1.-smoothstep(1.,3.4,abs(windowZ-11.1)));
    float highlights=reflectBay*exp(-1.64*abs(windowZ-7.61));
    float amberGlimmer=exp(-1.71*abs(windowY-7.95))*smoothstep(.01,1.,-refl.x)*(1.-smoothstep(9.,16.,windowZ));
    float workLights=exp(-.38*(p.x+27.)*(p.x+27.))*exp(-.036*(p.y+17.)*(p.y+17.));
    float trailingGlow=max(0.,1.-smoothstep(.0,.32,abs(refl.z-.44)))*smoothstep(-4.,12.,p.x);
    float beamLight=exp(-.46*abs(p.x+36.))*(1.-smoothstep(7.,9.,p.y));
    float rim=pow(1.-eyeN,3.);
    bounce+=glossy*sheen*(.024+.067*strips)*(.38+.81*rim);
    bounce+=float3(.82,.89,.95)*portal*glossy*(.084+.089*rim);
    bounce+=glossy*float3(.74,.92,1.12)*(.035*reflectedGlass+.085*highlights+.091*amberGlimmer+.045*workLights);
    bounce+=float3(1.,.81,.66)*(.018*trailingGlow+.038*beamLight);
    bounce*=1.-.31*smoothstep(19.,35.,radial);
    float2 cast=(ws.xy-ws.z*float2(.47,.58)/.67-AircraftAnchor.xy)*AircraftZoom;
    float shade=0.;
    if(max(abs(cast.x),abs(cast.y))<.47 && AircraftZoom>.0001){
        float2 uvCast=cast+.5;
        float2 du=float2(.52,.23)*AircraftZoom;
        float2 dv=float2(-du.y,du.x);
        shade=Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,uvCast,0.).a*.24;
        shade+=(Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,uvCast+du,0.).a+
            Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,uvCast-du,0.).a+
            Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,uvCast+dv,0.).a+
            Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,uvCast-dv,0.).a)*.115;
        shade+=(Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,uvCast+du+dv,0.).a+
            Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,uvCast-du-dv,0.).a+
            Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,uvCast+du-dv,0.).a+
            Texture2DSampleLevel(AircraftMask,AircraftMaskSampler,uvCast-du+dv,0.).a)*.075;
    }
    float2 under=q.xy*AircraftZoom*float2(5.2,10.9);
    float centre=exp(-dot(under,under))*smoothstep(.0001,.001,AircraftZoom);
    result=bounce*(1.-.63*shade)*(1.-.68*centre)*(.63+.37*smoothstep(.2,12.,36.+p.x));
    if(UV.y<0.)result*=1.-.99*smoothstep(.0,.94,-UV.y);
    if(UV.y>1.)result*=1.-.36*smoothstep(UV.y-.58,UV.y-.21,radial);
    result*=.89+.11*smoothstep(.17,1.2,abs(p.x+32.));
    float perimeter=min(41.-p.x,51.4-abs(p.y));
    result*=.62+.38*smoothstep(.0,5.,perimeter);
}else if(UV.x<2.5 && UV.x>1.5){
    result=tint*UV.y;
}else if(UV.x<3.5 && UV.x>2.5){
    float group=frac(p.y*.119+p.x*.089);
    float glazing=smoothstep(.4,12.3,p.z);
    float ray=abs(frac((p.y-.57)*.548+.5)-.5)*2.;
    result=tint*(.067+.74*glazing*glazing)*(.69+.31*group)*(.65+.35*smoothstep(.0,.24,ray));
    result+=float3(.12,.19,.24)*pow(saturate(1.-abs(reflection.z-.315)),13.);
    result+=float3(.068,.085,.11)*smoothstep(11.,12.94,p.z);
    result+=float3(.16,.19,.23)*pow(1.-eyeN,2.);
}else if(UV.x<4.5 && UV.x>3.5){
    float phase=frac(p.z/.244);
    float rib=smoothstep(.05,.18,phase)*(1.-smoothstep(.30,.46,phase));
    result*=.78+rib*.22;
}else if(UV.x<5.5 && UV.x>4.5){
    float joint=abs(frac(dot(p,float3(.25,.25,.0))+.5)-.5);
    result*=.74+.26*smoothstep(.001,.013,joint);
}
if(UV.x<.5 || UV.x>2.5){
    result*=.46+.54*smoothstep(.01,1.66,p.z);
    result*=.71+.29*smoothstep(.5,3.1,abs(p.z-8.2));
}
float fog=smoothstep(14.,39.,length(p.xy));
float mist=exp(-.14*abs(p.z-6.))*fog;
float volume=exp(-.12*abs(p.y-7.2))*smoothstep(14.,33.,-p.x);
result+=float3(.067,.099,.127)*(.085*fog+.117*mist+.69*volume);
return result;
""")
