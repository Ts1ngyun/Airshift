"""Additional Metal-only surface bindings used by embedded training maps."""
def emit(scope,shader):
    world=scope['world']
    finish=scope['end']
    plain=scope['surface']
    normal=plain.replace('float NL=',"""
// Reconstruct the tangent frame from the original UV map. Its handedness
// can differ across an atlas and its mirrored regions.
float3 cx=dfdx(W),cy=dfdy(W);
float2 ux=dfdx(UV),uy=dfdy(UV);
float det=ux.x*uy.y-ux.y*uy.x;
float3 tangent=(cx*uy.y-cy*ux.y)*(det<0.?-1.:1.);
float3 bitangent=(cy*ux.x-cx*uy.x)*(det<0.?-1.:1.);
tangent-=N*dot(tangent,N);
float strength=smoothstep(.0000000001,.00000001,dot(tangent,tangent));
tangent*=rsqrt(max(.00000000001,dot(tangent,tangent)));
float3 orth=cross(N,tangent);
orth*=dot(orth,bitangent)<0.?-1.:1.;
float2 xy=Bump.xy*2.-1.;
float nz=sqrt(max(.015,1.-dot(xy,xy)));
float3 mapped=N*nz+tangent*xy.x+orth*xy.y;
N=normalize(lerp(N,mapped,strength*(.83-.35*smoothstep(500.,1700.,D))));
float NL=""")
    shader('PracticeNormal',world+['Paint','Bump','UV','Asphalt'],normal+"""
float4 grain=Texture2DSample(Asphalt,AsphaltSampler,(W.xy+W.z*float2(.68,.34))/9.);
float3 albedo=Paint*clamp(1.+.21*(grain.g-.51),.90,1.09);
float3 rgb=(key+bounce)*albedo + key*.028*pow(saturate(dot(H,N)),21.);
"""+finish)
    # The source's combined texture blocks lack detail at cockpit range.
    # Keep the albedo in its original UVs. Use world-space joints on neutral
    # walls, fading before the sampling footprint reaches a panel cell.
    # These variants run only on SpaceCenter's built-in high-detail layer.
    architectural="""
float3 facet=cross(dfdx(W),dfdy(W));
float len2=dot(facet,facet);
facet*=rsqrt(max(1.e-18,len2));
facet*=dot(facet,E)<0.?-1.:1.;
float edgeAlign=max(abs(facet.z),max(abs(facet.y),abs(facet.x)));
float constructed=smoothstep(.944,.999,edgeAlign)*smoothstep(91.4,101.6,W.z);
float faceWeight=constructed*.62*smoothstep(.00000000008,.00000028,len2);
N=normalize(lerp(N,facet,faceWeight));
"""
    cladding="""
float ax=abs(facet.x),ay=abs(facet.y);
float3 fac=abs(facet);
float2 panelUV=fac.z>.75 ? W.xy/float2(5.6,3.6) : float2(ax>ay ? W.y : W.x,W.z-96.33)/float2(3.67,2.89);
float2 footprint=max(fwidth(panelUV),float2(.00007));
float2 uvGap=abs(frac(panelUV+.5)-.5);
float2 seams=(1.-smoothstep(float2(.0014),footprint+.0047,uvGap))*
             (1.-smoothstep(float2(.004),float2(.076),footprint));
float gray=max(max(Paint.r,Paint.g),Paint.b)-min(min(Paint.r,Paint.g),Paint.b);
float shade=dot(Paint,float3(.2126,.7152,.0722));
float cladding=constructed*(1.-smoothstep(.059,.205,gray))*smoothstep(.036,.155,shade);
float2 worldUV=(W.xy+float2(.42,.88)*W.z)/6.35;
float4 grain=Texture2DSample(Asphalt,AsphaltSampler,worldUV);
float micro=1.-smoothstep(80.,580.,D);
float gap=max(seams.x,seams.y);
float weep=(1.-smoothstep(.004,.19,uvGap.y))*(1.-smoothstep(.012,.073,footprint.y));
float relief=1.+(.26+.35*micro)*(grain.g-.52);
float3 albedo=Paint*clamp(relief,.82,1.121);
albedo*=1.-cladding*(.36*gap+.093*weep);
float3 rgb=(key+bounce)*albedo;
rgb+=key*(.017+cladding*.031)*pow(saturate(dot(H,N)),29.);
rgb+=cladding*gap*float3(.002,.003,.004);
"""
    for base,pins,label in [(plain,[],'PracticeCampus'),(normal,['Bump','UV'],'PracticeCampusNormal')]:
        source=base.replace('float NL=',architectural+'float NL=')
        shader(label,world+['Paint','Asphalt']+pins,source+cladding+finish)

    # The decoded material slots and available colour parameters are baked
    # into the vertices. Missing colour/normal images use filtered detail.
    pins=world+['Tint','Coverage','Granite','Asphalt','Slope']
    fallback="""
float id=floor(Coverage*255.+.5);
float3 src=pow(max(Tint.rgb,.001),2.2);
float3 triWeight=abs(N);
triWeight=triWeight*triWeight*triWeight;
triWeight/=max(.02,triWeight.x+triWeight.y+triWeight.z);
float2 planeXZ=float2(W.x,W.z);
float2 planeYZ=float2(W.y,W.z);
float2 plc=(triWeight.z>.53)?W.xy:(triWeight.y>triWeight.x?planeXZ:planeYZ);
float2 grainUV=(W.xy+W.z*float2(.35,.81))/4.7;
float4 a=Texture2DSample(Asphalt,AsphaltSampler,grainUV);
float4 dirt=Texture2DSample(Slope,SlopeSampler,(W.xy+W.z*.21)/63.);
float fade=1.-smoothstep(140.,860.,D);
float relief=clamp(1.+(.27+.23*fade)*(a.g-.46)+.38*(dirt.r-.51),.81,1.12);
float3 rgb=src*relief*(key+bounce);
// Stable, world-space fine variation on powder coat, roof seams and concrete.
// Fade before the footprint grows large enough for the ribs to alias.
float2 facadeUV=plc/float2(1.42,3.04);
float2 fw=clamp(fwidth(facadeUV),.0001,.54);
float2 edges=abs(frac(facadeUV+.5)-.5);
float2 joints=(1.-smoothstep(float2(.001),fw+.007,edges))*(1.-smoothstep(float2(.012),float2(.19),fw));
float2 sequence=floor(facadeUV);
float3 hashes=frac(float3(sequence.xyx)*float3(.1031,.1030,.0973));
hashes+=dot(hashes,hashes.yzx+33.33);
float panelVariation=(frac((hashes.x+hashes.y)*hashes.z)-.5)*.075*(1.-smoothstep(.04,.27,max(fw.x,fw.y)));
float rib=facadeUV.x*4.;
float narrow=1.-smoothstep(.044,.38,fwidth(rib));
float trough=(1.-smoothstep(.028,.071+min(.3,fwidth(rib)),abs(frac(rib+.5)-.5)))*narrow;
float weather=Texture2DSample(Asphalt,AsphaltSampler,facadeUV*float2(.981,.056)).r;
float waterRun=smoothstep(.56,.88,weather)*(1.-smoothstep(.01,.21,frac(-facadeUV.y)));
float surfaceRelief=1.+panelVariation-.083*trough-.068*waterRun-.13*joints.x-.105*joints.y;

float spec=pow(saturate(dot(N,H)),41.);
float3 sky=lerp(float3(.032,.048,.056),float3(.38,.51,.56),saturate(.38+.98*reflect(-E,N).z));
float2 pl=plc/float2(4.75,2.6);
float2 w=clamp(fwidth(pl),.0001,.48);
float2 edge=abs(frac(pl+.5)-.5);
float2 line=1.-smoothstep(float2(.0),w+.004,edge);
float thin=max(line.x,line.y)*(1.-smoothstep(.013,.081,max(w.x,w.y)));
if(id==2.){
    float3 stone=Texture2DSample(Granite,GraniteSampler,planeYZ/41.3).rgb*triWeight.x+
                 Texture2DSample(Granite,GraniteSampler,planeXZ/43.7+.43).rgb*triWeight.y+
                 Texture2DSample(Granite,GraniteSampler,W.xy/53.8).rgb*triWeight.z;
    float4 grain=Texture2DSample(Granite,GraniteSampler,(W.xy+float2(.42,.75)*W.z)/9.35);
    float cliffs=clamp(.9+1.62*(stone.g-.45)+.48*(a.r-.48)+fade*.67*(grain.b-.51),.34,1.49);
    rgb=(key+bounce)*src*cliffs*float3(.945,.99,1.024);
}else if(id==3.){
    float f=.21+.55*pow(1.-NV,3.);
    rgb=(src*.48+sky*f)*(.42+.58*exposureSun)+key*2.4*pow(saturate(dot(N,H)),160.);
}else if(id==1.){
    float concrete=clamp(1.+.37*(a.r-.456)+.26*(dirt.g-.46),.80,1.19);
    rgb*=(1.-.24*thin)*lerp(1.,concrete,.27+.45*fade);
}else if(id==6.){
    rgb*=.81+.12*fade*a.g;
}else if(id==7.){
    rgb+=src*.31;
}else{
    float sheen=id==4.?.24:.072;
    rgb+=key*spec*sheen+sky*sheen*(.19+.81*pow(1.-NV,4.));
    if(id==8.||id==10.){
        float grime=1.-.18*(1.-smoothstep(.0,.23,edge.y))*(1.-smoothstep(.013,.09,w.y));
        float joint=1.-thin*(id==8.?.34:.20);
        float metalRoughness=clamp(.96+.30*(a.r-.47)+.31*(dirt.g-.41),.74,1.16);
        rgb*=grime*joint*metalRoughness*lerp(1.,surfaceRelief,fade*(id==8.?.9:.67));
        rgb+=thin*sky*.022;
    }
    if(id==5.)rgb=lerp(rgb,rgb*.71,saturate((a.g-.61)*3.1)*fade);
}
"""
    shader('PracticeStructure',pins,plain+fallback+finish)
    # Tangents come from the supplied UVs, including mirrored charts. Compute
    # derivatives before diverging by material to avoid mip shimmer on edges.
    base=plain.replace("float NL=", """
uint instanceID=sections[faceID];
float2 dUVx=dfdx(UV),dUVy=dfdy(UV);
float3 gradX=dfdx(W),gradY=dfdy(W);
SurfaceSample coat={};
if(instanceID){
    coat=getSurface(bank,layers[instanceID],UV,dUVx,dUVy,D,i.rest.x);
    float signUV=dUVx.x*dUVy.y<dUVx.y*dUVy.x?-1.:1.;
    float3 axisX=(gradX*dUVy.y-gradY*dUVx.y)*signUV;
    float3 axisY=(gradY*dUVx.x-gradX*dUVy.x)*signUV;
    axisX-=N*dot(N,axisX);
    float strength=smoothstep(1.e-14,1.e-11,dot(axisX,axisX));
    axisX*=rsqrt(max(1.e-14,dot(axisX,axisX)));
    float3 ortho=cross(N,axisX);
    ortho*=dot(ortho,axisY)<0.?-1.:1.;
    float z=sqrt(max(.02,1.-dot(coat.bump,coat.bump)));
    float3 bump=N*z+axisX*coat.bump.x+ortho*coat.bump.y;
    N=normalize(lerp(N,bump,strength*(.81-.37*smoothstep(220.,960.,D))));
}
float NL=""")
    finishPaint="""
float3 rgb;
if(instanceID){
    if(coat.opacity<.34)discard_fragment();
    float gloss=1.-coat.rough;
    float3 R=reflect(-E,N);
    float3 env=lerp(float3(.101,.096,.081),float3(.41,.55,.65),saturate(.48+.74*R.z));
    float exponent=lerp(9.,186.,gloss*gloss);
    float fresnel=pow(1.-NV,4.);
    float3 response=lerp(float3(.036),coat.paint,coat.metal);
    float3 reflectance=lerp(response,float3(.80),fresnel);
    float lobe=pow(saturate(dot(N,H)),exponent);
    // Retain warm reflected ground light on the shaded sides of the dry
    // launch campus. The sky lobe includes the unoccluded upper hemisphere.
    float skyView=saturate(.58+.42*N.z);
    float3 groundFill=float3(.118,.097,.078)*(.49+.51*skyView)*(.76+.24*exposureSun);
    float3 lit=(key+bounce+groundFill)*coat.paint*(1.-.57*coat.metal);
    float3 sunSpec=key*lobe*reflectance*(.43+.018*exponent);
    float3 reflection=env*reflectance*(.28+.66*gloss)*(.47+.53*exposureSun);
    float3 ambientSpec=lerp(float3(.011,.009,.008),float3(.020,.026,.034),skyView);
    ambientSpec*=lerp(.74,1.3,gloss)*(1.-coat.metal*.75);
    rgb=lit*coat.occlusion+sunSpec+(reflection+ambientSpec)*sqrt(coat.occlusion)+coat.glow*.83;
    if(coat.glass>.5)rgb=lerp(rgb,env,clamp(.28+.51*fresnel,.2,.84))+.5*sunSpec;
}else{
"""
    shader('PracticeMapped',pins+['UV'],base+finishPaint+fallback.replace("float3 rgb=src","rgb=src")+"}\n"+finish)
