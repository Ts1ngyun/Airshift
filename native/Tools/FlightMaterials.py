# Executed in the UEAssets.py editor context. Sources are embedded in generated
# material assets so that standalone builds have no dependency on Python.
noise = """
struct RangeField
{
    float h(float2 p)
    {
        float3 q = frac(p.xyx * float3(0.1031,0.11369,0.13787));
        q += dot(q,q.yzx+19.19);
        return frac((q.x+q.y)*q.z);
    }
    float v(float2 x)
    {
        float2 i = floor(x), f = frac(x);
        f = f*f*(3.-2.*f);
        return lerp(lerp(h(i),h(i+float2(1,0)),f.x),
                    lerp(h(i+float2(0,1)),h(i+float2(1,1)),f.x),f.y);
    }
    float field(float2 x)
    {
        float r = 0, a = 0.54;
        [unroll] for(int j=0;j<5;++j) {
            r += a*v(x);
            x = float2(x.x*1.71+x.y*1.27,x.x*1.27-x.y*1.71)+1.2;
            a *= 0.49;
        }
        return r;
    }
};
RangeField rf;
"""
sun = """
float3 L = normalize(float3(392,400,590));
float3 E = normalize(Eye.xyz);
float3 S = float3(1.0,.88,.66);
float lightAngle=saturate(dot(-E,L));
"""
surface = sun + """
float3 W = PositionWS.xyz * .01;
float D = length(PositionWS.xyz-CameraWS.xyz)*.01;
float3 N = normalize(Axis.xyz);
N *= (dot(N,E)<0 ? -1.0 : 1.0);
float3 H = normalize(L+E);
float NV = saturate(dot(N,E));
float NL = saturate(dot(N,L));
float3 haze = lerp(float3(.315,.505,.68),float3(.86,.75,.61), pow(lightAngle,6.));
float3 key = float3(1.02,.935,.77)*NL;
float3 indirect = lerp(float3(.165,.153,.129),float3(.37,.457,.625),saturate(.55+N.z*.45));
float scatter = 1.-exp2(-max(0.,D-75.)*(.000096+.000000066*D));
"""
finish = """
return max(0.,lerp(rgb,haze,scatter));
"""
sky = noise + sun + """
float3 d = -E;
float elev = max(.0,d.z);
float glint = pow(lightAngle,7.);
float3 rim = lerp(float3(.56,.767,.97),float3(1.28,1.066,.80),glint);
float3 blue = lerp(float3(.100,.307,.62),float3(.025,.080,.212),smoothstep(.09,1.,elev));
float3 rgb = lerp(rim,blue,1.-exp(-elev*5.8));
rgb += S*(.23*glint+1.1*pow(lightAngle,184.)+8.*pow(lightAngle,2391.));
float sunDisc = smoothstep(.999931,.999964,lightAngle)*14.;
rgb += S*sunDisc;
if(d.z>0.012) {
    // Intersection with a curved cloud deck keeps the noise continuous as
    // the pilot crosses the horizon and rolls through the zenith.
    float2 uv = d.xy*4.05/(sqrt(.16+d.z*d.z)+d.z)+CameraWS.xy*.000006+float2(Clock*.002,Clock*.001);
    uv.x *= .92;
    uv += .31*float2(rf.v(uv+1.283),rf.v(uv.yx+.84));
    float q = rf.field(uv);
    float breakup = rf.v(uv*21.)-.5;
    float bank = smoothstep(.485,.719,q + .046*breakup);
    float scatter = smoothstep(.012,.144,elev);
    float back = rf.field(uv + L.xy*.115);
    float silver = saturate(.5+(q-back)*3.5);
    float3 cloud = lerp(float3(.36,.477,.60),float3(1.34,1.37,1.38),silver);
    cloud += S*glint*1.32;
    rgb = lerp(rgb,cloud,bank*scatter*.865);
} else {
    rgb=lerp(rim,float3(.024,.117,.168),1.-exp(6.*min(0.,d.z)));
}
return rgb;
"""
shader("Sky",["Eye","CameraWS","Clock"],sky)
world=["PositionWS","Eye","Axis","CameraWS"]
shader("Coast",world+["Tint"],noise+surface+"""
float2 uv=W.xy+W.z*float2(.7,.3);
float fade = 1.-smoothstep(260.,1400.,D);
float medium = rf.v(uv*.076);
float local = (rf.v(uv*.45)-.5)*fade + (rf.v(uv*1.31)-.5)*saturate(1.-D/260.);
float geology=rf.v(uv*.013)+.4*rf.v(uv*.032);
float3 earth = pow(max(.001,Tint.rgb),2.2) * (.78+.21*medium+.16*local+.183*geology);
earth *= lerp(float3(1.,.98,.96),float3(.78,1.03,.81),saturate(5.*(earth.g-earth.r)));
float shadow = 1.-.25*smoothstep(.46,.77,rf.v(W.xy*.0027));
float3 rgb = earth*(indirect + key*shadow)*1.13;
"""+finish)
shader("Structure",world+["Tint"],surface+"""
float3 rgb = pow(max(.001,Tint.rgb),2.2)*(indirect+key)*1.14;
rgb += pow(saturate(dot(H,N)),44.)*.042*NL;
"""+finish)
shader("Sea",world+["Tint","Clock"],noise+surface+"""
float2 p = W.xy*float2(.060,.204);
float a=rf.v(p+float2(.12,-.34)*Clock)-.5;
float b=rf.v(p.yx*float2(.43,1.63)+float2(.23,.08)*Clock)-.5;
float micro=rf.v(float2(.64,2.4)*W.xy-Clock*.72)-.5;
float fine=1.-smoothstep(180.,940.,D);
float3 ripple = normalize(float3(.16*a+.05*b,.087*a+.205*b+.13*micro*fine,1.));
float specular=pow(saturate(dot(ripple,H)),255.)*1.06+pow(saturate(dot(ripple,H)),2048.)*4.;
float fresnel=pow(1.-saturate(dot(ripple,E)),4.);
float3 water=pow(max(Tint.rgb,.001),2.2)*float3(.86,1.14,1.19)*(.96+.15*a+.11*b+.11*micro*fine);
float3 rgb=lerp(water,float3(.423,.653,.86),.71*fresnel+.026)+S*specular;
"""+finish)
airframe = """
float3 albedo=max(Paint.rgb,.003);
float3 diffuse=indirect+key;
float3 rgb = albedo*diffuse*1.32;
float3 refl = reflect(-E,N);
float grazing = pow(1.-NV,4.);
float3 skyColor=lerp(float3(.028,.053,.061),float3(.34,.55,.81),smoothstep(-.12,.13,refl.z));
rgb += skyColor*(.03+.22*grazing)*gloss;
rgb += S*(pow(saturate(dot(H,N)),78.)*.39+pow(saturate(dot(H,N)),14.)*.081)*gloss*NL;
"""
shader("Hull",world+["Paint"],surface+"float gloss = .61;\n"+airframe+finish)
shader("Alloy",world+["Paint","Bump","Finish"],surface+"""
float gloss=.31+.84*Finish.r;
float3 basis = normalize(cross(abs(N.z)<.97?float3(0,0,1):float3(0,1,0),N));
N=normalize(N + .11*(basis*(Bump.r-.5)+cross(N,basis)*(Bump.g-.5)));
"""+airframe+finish)
shader("Screen",["Paint"],"return Paint.rgb*1.38;")
shader("Glass",["Eye","Axis"],sun+"""
float3 R = reflect(-E,normalize(Axis.xyz));
float3 env = lerp(float3(.008,.026,.038),float3(.074,.22,.33),smoothstep(-.10,.12,R.z));
return env + pow(saturate(dot(R,L)),190.)*S*3.;
""",(["Eye","Axis"],"return .47+.46*pow(1.-saturate(abs(dot(Eye.xyz,Axis.xyz))),2.);"))
for category, gain, additive in [("Flame",4.6,True),("Vapor",1.2,False)]:
    shader(category,["Tint"],"return pow(max(Tint.rgb,.0001),2.2)*"+str(gain)+";",
        (["UV","Coverage"],"float2 p=UV.xy*2.-1.;return Coverage*pow(saturate(1.-dot(p,p)),1.55);"),additive)
shader("Shell",["Tint"],"return pow(max(Tint.rgb,.0001),2.2)*1.2;")
