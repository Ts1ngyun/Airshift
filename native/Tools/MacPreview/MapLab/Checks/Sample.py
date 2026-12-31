"""Generate the original Jilan civil airfield OBJ, MTL and ground atlas.

Uses only the Python standard library. Local seed and fixed world coordinates
keep the same sample deployments and the airport's 1920 m square footprint.
"""
import math
import multiprocessing
import os
from pathlib import Path
import random
import struct
import sys
import zlib


def clip(x):
    return max(0.,min(1.,x))

def smooth(x):
    t=clip(x)
    return t*t*(3-2*t)

rng=random.Random(7303629)
lattice=[rng.uniform(-1.,1.) for i in range(256*256)]

def noise(x,y):
    a=math.floor(x)
    b=math.floor(y)
    u=x-a
    v=y-b
    u=u*u*(3-2*u)
    v=v*v*(3-2*v)
    r=(b&255)*256
    s=((b+1)&255)*256
    p=a&255
    q=(a+1)&255
    return ((1-u)*lattice[r+p]+u*lattice[r+q])*(1-v)+((1-u)*lattice[s+p]+u*lattice[s+q])*v

def peak(x,y,rx,ry):
    z=1-(x/rx)**2-(y/ry)**2
    return z*z if z>0. else 0.

def ground(x,y):
    # Leave grades at the airfield, ramp and deployment routes invariant.
    if -130.<y<239. and -735.<x<724.:
        return max(0.,(-y-96.)*38/180)*smooth((127.-abs(x-64))/81)
    u=x+33.*noise(.004*x,.006*y)+12*noise(.028*y,.016*x)
    v=y+28.*noise(.009*y+11.,.007*x)+15.*noise(.017*x,.018*y)
    hills=70*peak(u-48,v+391,376,292)+137*peak(u-458,v+627,454,311)
    hills+=66*peak(u-128,v-546,415,265)+112*peak(u+389,v-658,422,290)
    hills+=52*peak(u+357,v+479,308,324)+47*peak(u+682,v+687,249,364)
    hills+=43*peak(u-702,v-427,270,416)+36*peak(u+18,v+782,400,204)
    hills*=1+.18*noise(.012*x+.009*y,-.009*x+.012*y)+.095*noise(.035*x,.028*y)
    hills*=smooth((abs(y)-156.)/125.) if y<0. else smooth((y-240.)/92.)
    hills+=9.5*peak(u+839,v+362,145,312)+14.5*peak(u-813,v-240,185,256)
    # The optional designator sits on a surveyed ledge in the workshop example.
    ledge=math.hypot(x-330.,y+276.)
    if ledge<143.:
        plateau=86.*peak(x-90.,y+355.,380.,264.)+154.*peak(x-458.,y+627.,470.,310.)
        plateau*=1.+.06*math.cos(.038*x+.02*y)*math.sin(.019*x+.014*y)
        delta=smooth((143.-ledge)/107.)
        hills+=delta*(plateau-hills)
    # Anchor the summit and height of the original northwest peak.
    summit=math.hypot(x-416.,y+640.)
    if summit<161.:
        northwest=86.*peak(x-90.,y+355.,380.,264.)+154.*peak(x-458.,y+627.,470.,310.)
        northwest*=1.+.06*math.cos(.038*x+.02*y)*math.sin(.019*x+.014*y)
        hills+=smooth((161.-summit)/69.)*(northwest-hills)
    track=smooth((154-abs(x-64))/110.)*smooth((y+522.)/93.)*smooth((-y-17.)/79.)
    westRamp=min(38.,max(0.,(-y-96)*38/180))
    hills=(1-track)*hills+track*westRamp
    # Low belts of gravel break the straight horizon on the three open sides.
    border=max(abs(x),abs(y))
    rim=peak(border-867.-27.*noise(.006*x,.006*y),0.,116.,1.)
    rim*=smooth((abs(y)-76.)/176.) if abs(x)>abs(y) else 1.
    rim*=16.+8.*noise(.012*x+.004*y,.016*y)+10.*noise(.004*y+.003*x,.001*x)
    return max(0.,(hills+rim)*smooth((960-border)/98.))

grid=[[ground(-960+16*i,-960+16*j) for j in range(121)] for i in range(121)]
def height(x,y):
    i=x/16.+60
    j=y/16.+60
    a=min(119,max(0,int(i)))
    b=min(119,max(0,int(j)))
    u=i-a
    v=j-b
    row,following=grid[a],grid[a+1]
    return (row[b]*(1-v)+row[b+1]*v)*(1-u)+(following[b]*(1-v)+following[b+1]*v)*u

SIZE=1280
step=1920./SIZE
def pixels(row):
    x=960.-(row+.5)*step
    ax=abs(x)
    data=bytearray(1+3*SIZE)
    rand=random.Random(52846+row)
    for j in range(SIZE):
        y=-960.+(j+.5)*step
        ay=abs(y)
        # Interleaved, rotated octaves for alpine grass, heather and gravel.
        a=noise(.0068*x+.0031*y,.0068*y-.0031*x)
        b=noise(.0189*x-.0081*y,.0189*y+.0081*x)
        c=noise(.046*x+.031*y,.046*y-.031*x)
        d=noise(.136*x-.064*y,.136*y+.064*x)
        f=noise(.24*x+.19*y,.24*y-.19*x)
        grain=rand.random()-.5
        h=height(x,y)
        field=smooth((778.-ax+62*b+24*c)/218.)*smooth((378.-ay+40*a+45*b+29*c)/215.)
        edging=smooth((max(ax,ay)-648.+118*b+42*d)/239.)
        hue=13*a+11*b+8*c+8*d+9*f+23*grain
        wind=10.*noise(x*.003+.002*y+4.,y*.011+.001*x-14.)
        # Fade into the cooler pasture outside the imported apron.
        edge=smooth((max(ax,ay)-750.+61.*b+23.*f)/171.)
        base=82.+.83*hue+.91*wind+12*field+1.6*edging
        grass=(base+5*a+6*b+3.*edge,base+6.5-5.5*a+3*c-1.8*edge,base*.78+5.5-7*a-3*c+7.*edge)
        stone=smooth((h+24.*a+14.*b+14.*d+22.*f-52.)/49.)
        if stone:
            shade=98+16*a+19*b+14*c+12*d+12*f+25*grain
            grass=tuple(v*(1-stone)+stone*(shade+o) for v,o in zip(grass,(6,4,0)))
        rgb=grass
        # Keep the main tarmac and apron flush, including expansion joints.
        apron=max(ax-324,abs(y-128.)-94.)
        if apron<4:
            seams=abs((x+4)%14.-7.)<.5 or abs((y+1)%13.-6.5)<.5
            stain=noise(x*.049+35.,y*.048)*10+noise(x//14.,y//13.)*5
            lum=137+stain+4*f+9*grain-(15 if seams else 0)
            if apron>0:lum=99+8*f+9*grain
            rgb=(lum+3,lum+2,lum-3)
        # Narrow airport maintenance lane around the far side of the apron.
        lane=abs(y-214.) if ax<441 else abs(math.hypot(ax-441.,y-155.)-59.)
        if 314.<ax<508. and lane<6. and 154.<y<223.:
            gravel=100.+5*b+7*c+7*grain
            if lane>4.:gravel=108.+hue
            rgb=(gravel+1.,gravel+1.,gravel-6.)
        # Curved taxi entrances, the parallel taxiway and ramp spur.
        dist=abs(y-155.) if ax<=500 else 1e3
        if 14.<y<155.:
            dist=min(dist,abs(ax-500.),abs(ax-284.))
            if y<55.:
                dist=min(dist,math.hypot(max(0.,abs(ax-500.)-7.),max(0.,y-25.)))
            if y>121. and 462.<ax<504.:
                dist=min(dist,abs(math.hypot(ax-468.,y-123.)-32.))
        if -380.<y<0.:
            dist=min(dist,abs(x-64.)+2.3)
        if dist<14.:
            lum=63+4*b+3*c+5*f+9*grain
            if dist>10.:lum=96+6*grain+8*c
            rgb=(lum+2,lum+4,lum+4)
        # Rubber deposits happen mainly in the two touchdown zones.
        if ay<34 and ax<727:
            black=math.exp(-((ax-492.)/137.)**2)
            rubber=math.exp(-((ay-4.)/3.2)**2)*black
            stria=noise(x*.017,y*.46)
            tyre=math.exp(-((ay-5.)/1.2)**2)*black*max(.1,1.+stria)
            tone=68.+4.*b+3.*c+3.*f+7.*grain+4.*stria-18.*rubber-10*tyre
            if ay>25.5 or ax>705:tone=86+6*b+7*c+9*grain
            if ay>32. or ax>721:tone=102+5*a+6*d+11*grain
            rgb=(tone,tone+3.,tone+4.)
        # Plateau helipad and waiting circle. Height remains exactly 38 m.
        u,v=x-64.,y+371.
        if abs(u)<38. and abs(v)<38.:
            tone=120.+5*c+9*grain
            if max(abs(u),abs(v))>35.:tone=78.+5*b
            rgb=(tone+4,tone+4,tone)
            if 24.<math.hypot(u,v)<26. or (6<=abs(v)<9 and abs(u)<12) or (abs(v)<9 and abs(u)<1.8):
                rgb=(209,208,194)
        off=1+3*j
        data[off]=min(255,max(0,int(rgb[0])))
        data[off+1]=min(255,max(0,int(rgb[1])))
        data[off+2]=min(255,max(0,int(rgb[2])))
    return bytes(data)

def chunk(tag,data):
    return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))

def makeTexture(dest):
    jobs=min(5,os.cpu_count() or 1)
    with multiprocessing.get_context("spawn").Pool(jobs) as pool:
        data=b''.join(pool.imap(pixels,range(SIZE),chunksize=16))
    png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',SIZE,SIZE,8,2,0,0,0))
    png+=chunk(b'IDAT',zlib.compress(data,4))+chunk(b'IEND',b'')
    (dest/'runway.png').write_bytes(png)

# Surface palette specified in sRGB. Wavefront diffuse colours are linear.
palette={
    'marking':'d5d2c5','white':'e1dfd5','faded':'acab9e','amber':'e7b147',
    'charcoal':'292e30','bitumen':'454b4a','roof':'7a888e','skylight':'a9bfc6',
    'steel':'6b7476','frame':'424d54','whitecap':'c4c5be','siding':'b2b3ab',
    'limestone':'a49f91','coal':'313b42','glass':'37515f','reflection':'526b76',
    'concrete':'898982','slate':'51616d','oxide':'a04a32','red':'c94b2e',
    'blue':'496474','warm':'b68b56','door':'5d696c','sand':'a99a7d',
    'rail':'c4bcab','oak':'594737','leaf':'475d45','shade':'2c3e32',
    'moss':'596743','pine':'324d40','green':'4e654a','wet':'32483b',
    'bark':'41362d','lichen':'6c7066','stone':'68675f','rock':'525950',
}
out=['mtllib runway.mtl','o Airfield','s off','usemtl FIELD']
count=0
material='FIELD'
def baseMesh():
    global count
    for i,row in enumerate(grid):
        for j,z in enumerate(row):
            out.append(f'v {16*(i-60)} {16*(j-60)} {z:.4f}')
            out.append(f'vt {j/120:.8f} {i/120:.8f}')
            count+=1
    for i in range(120):
        for j in range(120):
            k=i*121+j+1
            out.append('f '+' '.join(f'{a}/{a}' for a in [k,k+121,k+122,k+1]))

def face(paint,*pts):
    global count,material
    if material!=paint:
        out.append('usemtl '+paint)
        material=paint
    first=count+1
    for x,y,z in pts:
        if z < -.001 or abs(x)>960 or abs(y)>960:
            raise ValueError((x,y,z))
        out.append(f'v {x:.4f} {y:.4f} {z:.4f}')
        count+=1
    out.append('f '+' '.join(str(a) for a in range(first,count+1)))

def horizontal(paint,x,y,z,sx,sy):
    a,b=sx*.5,sy*.5
    face(paint,(x-a,y-b,z),(x+a,y-b,z),(x+a,y+b,z),(x-a,y+b,z))

def block(paint,x,y,z,sx,sy,sz,cap=None):
    corners=[(x+i*sx*.5,y+j*sy*.5,z) for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))]
    roof=[(a,b,z+sz) for a,b,_ in corners]
    for j in range(4):
        face(paint,corners[j-1],corners[j],roof[j],roof[j-1])
    face(cap or paint,*roof)
    if z>0.:
        face(paint,*corners[::-1])

def ring(x,y,z,r,n,rot=0):
    return [(x+r*math.cos(rot+i*math.tau/n),y+r*math.sin(rot+i*math.tau/n),z) for i in range(n)]

def joining(paint,lower,upper,top=True):
    for i in range(len(lower)):
        tone=paint if isinstance(paint,str) else paint[i%len(paint)]
        face(tone,lower[i-1],lower[i],upper[i],upper[i-1])
    if top:face(paint if isinstance(paint,str) else paint[0],*upper)

def cylinder(paint,x,y,z,r,h,n=8,r2=None,rot=0):
    low=ring(x,y,z,r,n,rot)
    high=ring(x,y,z+h,r if r2 is None else r2,n,rot)
    joining(paint,low,high)

def stripe(paint,x1,y1,x2,y2,width,z=.026):
    dx,dy=x2-x1,y2-y1
    r=width*.5/max(.001,math.hypot(dx,dy))
    u,v=-dy*r,dx*r
    face(paint,(x1-u,y1-v,z),(x2-u,y2-v,z),(x2+u,y2+v,z),(x1+u,y1+v,z))

def arc(paint,x,y,r,angle,turn,width,z=.026,segments=12):
    for k in range(segments):
        a=(angle+k*turn/segments)*math.pi/180
        b=(angle+(k+1)*turn/segments)*math.pi/180
        def at(t,R):
            return x+R*math.cos(t),y+R*math.sin(t),z
        h=width*.5
        face(paint,at(a,r-h),at(a,r+h),at(b,r+h),at(b,r-h))

def glyph(paint,digit,origin,dx,dy):
    # Stencil numerals in a 7 by 11 grid. Axes can be any two planes.
    codes=['abcedf','bc','abged','abgcd','fgbc','afgcd','afgecd','abc','abcdefg','abcdfg']
    bars={'a':(1,10,6,11),'b':(6,6,7,10),'c':(6,1,7,5),'d':(1,0,6,1),
          'e':(0,1,1,5),'f':(0,6,1,10),'g':(1,5,6,6)}
    def point(u,v):
        return tuple(origin[k]+u*dx[k]+v*dy[k] for k in range(3))
    for letter in codes[digit]:
        x1,y1,x2,y2=bars[letter]
        face(paint,point(x1,y1),point(x2,y1),point(x2,y2),point(x1,y2))

def runway():
    # Runway 18/36 has 45 m between side stripes and 1410 m of usable asphalt.
    for i in (-1,1):
        stripe('marking',-703,22.5*i,703,22.5*i,.78)
        for side in (-1,1):
            for j in range(6):
                horizontal('marking',i*678,side*(2.65+j*3.19),.023,37.,1.72)
            horizontal('marking',i*452.,side*12.,.022,36.,5.5)
            for at in (545.,321.):
                for y in (11.5,14.8):
                    horizontal('marking',i*at,side*y,.021,20.,1.15)
        for k in range(5):
            horizontal('marking',i*(48+118*k),0.,.022,51.,.85)
            horizontal('marking',i*(104+118*k),0.,.022,20.,.85)
        # South approach reads 36. North approach reads 18.
        left,right=(3,6) if i<0 else (1,8)
        for digit,east in ((left,-12.5),(right,2.)):
            if digit==1:east-=3.5
            glyph('marking',digit,(i*646.,-i*east,.031),(0.,-i*1.48,0.),(-i*2.19,0.,0.))
        horizontal('marking',i*705.,0.,.032,1.4,46.)
        for y in range(-21,22,7):
            stripe('amber',i*710,y-2.9,i*718,y+2.5,1.06)
        # Taxiway lines are continuous. They flare into curves at the runway.
        stripe('amber',-468.,155+i*.56,468.,155+i*.56,.38)
        stripe('marking',-466.,155+i*9.45,466.,155+i*9.45,.31)
        for sign in (-1,1):
            x=sign*500.;r=30.
            arc('amber',sign*470.,125.,r+i*.52,0 if sign>0 else 90,90,.26)
            stripe('amber',x+sign*i*.52,31.,x+sign*i*.52,125.,.26)
            arc('amber',x+i*r,30.,r,-90,-90*i,.32,.032)
            stripe('amber',x-9,51+i*.84,x+9,51+i*.84,.43,.033)
            for off in range(-7,9,3):
                horizontal('amber',x+off,54+i*.65,.034,1.42,.34)
    horizontal('marking',0.,0.,.022,33.,.85)
    for sign in (-1,1):
        x=sign*284.
        stripe('amber',x,40.,x,151.,.4)
        for direction in (-1,1):
            arc('amber',x+direction*27.,27.,27.,-90,-90*direction,.33)
            stripe('amber',x-8.,46+direction*.8,x+8.,46+direction*.8,.42,.035)
            arc('amber',x+direction*13.,142.,13.,90,90*direction,.34)
        for y in (64.,131.,176.,206.):
            stripe('faded',sign*22.,y,sign*266.,y,.28,.026)
        for y in (171.,212.):
            stripe('marking',sign*50.,y,sign*315.,y,.25,.026)
    for x in (-190.,-115.,155.,225.):
        stripe('amber',x,46.,x,81.,.39,.022)
        arc('amber',x,72.,13.,0,-180,.28)
        stripe('amber',x-5.,77.,x+5.,77.,.46)
        stripe('amber',x-5.,68.,x+5.,68.,.46)
    # Obstruction lights, runway edge lights and visual approach slope lamps.
    for j in range(4):
        block('siding',-452+7*j,-44,.01,2.4,1.7,.86)
        block('white' if j<2 else 'red',-452+7*j,-44,.87,2.6,1.8,.46)
    for side in (-1,1):
        for k in range(-11,12):
            x=k*60.
            if side>0 and (abs(abs(x)-500.)<42. or abs(abs(x)-284.)<35.):continue
            block('charcoal',x,side*25.5,.01,.42,.4,.32,'white')
        for x in (-690,-495,-280,282,496,690):
            if side>0 and abs(x)<600:continue
            block('coal',x,side*39.,0.,3.8,.7,1.39,'amber')
            block('amber',x,side*39.,.36,3.85,.74,.83)
    # Short approach light bars beyond both thresholds.
    for s in (-1,1):
        for j in range(4):
            x=s*(742.+22*j)
            deck=height(x,0.)
            for y in (-3.5,3.5):
                block('steel',x,y,max(0.,deck-.65),.46,.45,1.2+min(.65,deck))
            block('oxide',x,0.,deck+1.2,.59,9.2,.29,'white')

def hangar(x,number,span,depth,high,trim):
    # Hangars face the runway. Side walls stop short of the walking patrol.
    y=104.
    end=span*.5
    side=depth*.5
    front=y-side
    ridge=high+4.1
    block('concrete',x,y,0.,span,depth,1.25)
    block('siding',x,y,1.25,span,depth,high-1.25)
    for sideSign in (-1,1):
        # Shallow steel gables, fascia and roof light strips.
        Y=y+sideSign*(side+.96)
        face('roof',(x-end-.7,y,ridge),(x+end+.7,y,ridge),
                    (x+end+.7,Y,high),(x-end-.7,Y,high))
        block(trim,x,Y,high-.68,span+1.64,.32,.8)
        block('siding',x,y+sideSign*(side+.23),high-2.15,span+.4,.26,1.28)
        for j in range(15):
            X=x-end+span*j/14.
            face('steel',(X-.1,y,ridge+.08),(X+.1,y,ridge+.08),
                    (X+.1,Y,high+.08),(X-.1,Y,high+.08))
        for j in range(4):
            X=x+(-1.5+j)*11.3
            y1,y2=y+sideSign*4.5,y+sideSign*10.8
            z1,z2=ridge+.15-(ridge-high)*4.5/(side+.96),ridge+.15-(ridge-high)*10.8/(side+.96)
            face('skylight',(X-2.,y1,z1),(X+2.,y1,z1),(X+2.,y2,z2),(X-2.,y2,z2))
        X=x+sideSign*(end+.02)
        face('whitecap',(X,y-side,high-.04),(X,y,ridge-.06),(X,y+side,high-.04))
        # Side pilasters, clerestory windows, service door and bay ID.
        for j in range(6):
            yj=y+(j-2.5)*(depth-4)/6.
            block('glass' if j%3 else 'reflection',X+sideSign*.11,yj,high-4.5,.32,(depth-4)/6.-.35,2.33)
            block('steel',X+sideSign*.2,yj,high-3.56,.37,(depth-4)/6.-.18,.095)
        for j in range(7):
            yj=y+(j-3.)*(depth-4)/6.
            block('whitecap',X+sideSign*.23,yj,1.32,.39,.33,high-1.43)
        block(trim,X+sideSign*.27,y,high-.99,.46,depth,.68)
        block('slate',X+sideSign*.12,y+side-5.,.02,.35,3.,4.1)
        block('whitecap',X+sideSign*.54,y+side-5.,4.15,1.2,3.8,.24)
        block(trim,X+sideSign*.19,y-9.,2.,.42,6.8,6.5)
        glyph('white',number,(X+sideSign*.43,y-9.+sideSign*1.57,2.9),(0.,-sideSign*.45,0.),(0.,0.,.43))
    block('whitecap',x,y,ridge-.04,span+1.3,.63,.3)
    # Sliding door leaves and window rails.
    opening=span*.78
    block('coal',x,front-.18,.08,opening+.9,.8,high-2.57)
    for j in range(6):
        X=x+opening*((j+.5)/6-.5)
        block('door' if (j+number)%3 else 'steel',X,front-.55,.16,opening/6-.27,.28,high-3.24)
        block('glass',X,front-.8,high-6.32,opening/6-.54,.24,1.72)
        block('frame',X,front-.91,.13,.10,.15,high-3.31)
    block('whitecap',x,front-1.11,high-2.82,opening+1.52,2.19,.27)
    for sign in (-1,1):
        X=x+sign*(end-1.49)
        block(trim,X,front-.43,.21,1.09,.83,high-.63)
        block('amber',X,front-2.,0.,.36,.39,1.19)
    # Ridge ventilator boxes.
    for u in (-.3,0,.3):
        block('slate',x+u*span,y,ridge-.03,3.9,1.64,.45,'whitecap')

def tower():
    x,y=-6.,92.
    rot=math.pi/8
    cylinder('concrete',x,y,0.,8.8,2.25,8,8.35,rot)
    cylinder('whitecap',x,y,2.25,6.65,25.,8,4.27,rot)
    # A narrow glazed stairwell follows the taper of the octagonal shaft.
    for s in (-1,1):
        for j in range(5):
            z=3.5+j*4.1
            def at(k,h):
                return x+s*(6.33-.089*(h-2.25)),y+k,h
            face('slate',at(-1.69,z),at(1.69,z),at(1.69,z+3.34),at(-1.69,z+3.34))
            face('glass',at(-2.23,z),at(-1.92,z),at(-1.92,z+3.34),at(-2.23,z+3.34))
    cylinder('slate',x,y,26.3,5.1,1.45,8,5.44,rot)
    cylinder('siding',x,y,27.75,5.18,3.38,8,9.85,rot)
    cylinder('frame',x,y,31.13,10.32,.58,8,None,rot)
    cylinder('whitecap',x,y,31.71,9.48,2.17,8,9.98,rot)
    cylinder('oxide',x,y,33.88,10.18,.62,8,None,rot)
    cylinder('frame',x,y,34.5,11.76,.42,8,None,rot)
    cylinder(['glass','reflection','glass','slate'],x,y,34.92,9.23,5.38,8,10.69,rot)
    low=ring(x,y,34.88,9.26,8,rot)
    high=ring(x,y,40.3,10.72,8,rot)
    for j in range(8):
        for q in (0.,.5):
            def point(row,offset):
                return tuple(a+(b-a)*(q+offset) for a,b in zip(row[j-1],row[j]))
            face('rail',point(low,-.021),point(low,.021),point(high,.021),point(high,-.021))
    cylinder('frame',x,y,40.3,11.61,.54,8,None,rot)
    cylinder('whitecap',x,y,40.84,11.52,1.11,8,10.81,rot)
    cylinder('steel',x,y,41.95,10.81,1.05,8,7.,rot)
    # Observation gallery guard rail with open gaps.
    rim=ring(x,y,35.87,11.26,8,rot)
    for k,(X,Y,Z) in enumerate(rim):
        block('rail',X,Y,34.85,.13,.13,1.25)
        a,b=rim[k-1],rim[k]
        face('rail',a,b,(b[0],b[1],Z+.13),(a[0],a[1],Z+.13))
    for dx,dy,h in ((4.,0.,6.4),(-3.,2.,3.5),(2.,-4.,4.35)):
        cylinder('steel',x+dx,y+dy,43.,.18,h,6,.095)
        cylinder('red',x+dx,y+dy,43.+h,.26,.38,6)
    block('slate',x+2.5,y+3.,43.,2.6,2.3,1.5,'whitecap')
    # Arrivals hall with a glazed facade, sheltered entrances and air handlers.
    block('concrete',-6,114,0,83,17,1.26)
    block('limestone',-6,114,1.26,83,17,7.8)
    block('siding',-6,114,9.06,84.5,18.5,.82,'roof')
    for j in range(18):
        X=-45.+j*4.57
        block('glass' if j%4 else 'reflection',X,105.32,2.12,4.35,.45,5.22)
        block('whitecap',X+2.25,105.08,.03,.28,.58,8.88)
    block('slate',-6,102.13,5.98,81,6.77,.36,'steel')
    for j in range(8):
        block('rail',-45+j*11.1,99.7,0.,.29,.34,6.15)
    for j in (-32,-21,14,24):
        block('whitecap',j,115.,9.88,5.9,3.22,1.16,'steel')
    for j in (-44,32):
        block('frame',j,108.31,.05,5.,8.,10.4,'whitecap')
    for dx in (-18,18):
        block('slate',x+dx,y,.03,9.7,9.7,5.8,'roof')
        block('glass',x+dx,y-4.82,2.1,7.8,.41,2.05)

def fuelStore():
    for x in (-261.,-232.,206.,235.):
        y=194.
        block('concrete',x,y,.0,26.,26.,.43)
        cylinder('siding',x,y,.43,10.,9.75,16)
        cylinder('oxide',x,y,7.7,10.09,.7,16)
        cylinder('frame',x,y,10.12,10.28,.38,16)
        cylinder('whitecap',x,y,10.5,10.,1.15,16,3.8)
        cylinder('steel',x,y,11.65,1.3,.71,8)
        block('steel',x-9.95,y,.6,.53,1.26,10.)
    for x in (-167.,139.):
        block('concrete',x,195.,0.,65.,31.,.9)
        block('siding',x,195.,.9,64.,30.,9.4)
        block('steel',x,195.,10.3,65.6,31.6,.74,'roof')
        for j in range(5):
            block('door',x+12*(j-2),179.9,.2,8.8,.55,7.82)
            block('amber',x+12*(j-2),179.52,7.5,8.86,.36,.51)
        for sign in (-1,1):
            block('blue',x+32.*sign,195.,6.11,.4,30.,2.2)
            for j in range(6):
                X=x-25.+10.*j
                block('steel',X,195.+7.*sign,11.04,7.2,3.9,.28,'skylight')
                for n in (-1,1):
                    block('frame',X+n*1.27,195.+7.*sign,11.3,.13,4.,.15)
        for j in (-19,19):
            block('siding',x+j,195.,11.04,4.8,2.6,1.6,'frame')
            for k in (-1,1):
                cylinder('steel',x+j+1.1*k,195.,12.64,.87,.23)
        block('frame',x,178.36,8.63,62.,3.83,.47,'steel')
    for j in range(11):
        for k in range(2 if j%4 else 3):
            x=-93.+16.6*j
            y=185+8*k
            for level in range(2 if (j+3*k)%5==0 else 1):
                tone=('oxide','blue','sand','door','warm','whitecap')[(j+3*k+2*level)%6]
                z=3.31*level+.05
                block(tone,x,y,z,12.3,3.48,3.3)
                for s in (-1,1):
                    block('rail',x+5.87*s,y-1.72,z,.17,.17,3.31)
    # Baggage tugs and airport maintenance vans, away from patrol paths.
    for j in range(9):
        x=-104.+18*j
        y=168.+(j%3)*1.71
        block('coal',x,y,.14,5.22,2.28,.57)
        block('whitecap' if j%2 else 'warm',x,y,.61,5.76,2.46,1.01)
        block('glass',x+1.21,y,1.53,2.49,2.26,.89,'whitecap')
        for s in (-1,1):
            for t in (-1,1):
                block('charcoal',x+s*1.8,y+t*1.1,.01,.9,.47,.87)

def lamps():
    for x in (-320.,-246.,-58.,66.,270.,320.):
        for y in (57.,174.):
            block('concrete',x,y,0.,1.12,1.12,1.4)
            cylinder('steel',x,y,1.4,.28,17.4,6,.16)
            block('steel',x,y,18.7,4.,.43,.31)
            for k in (-1,0,1):
                block('whitecap',x+k*1.46,y-.3,18.9,1.1,.86,.98,'frame')
    for x,y in ((-552.,-99.),(579.,75.)):
        cylinder('rail',x,y,0.,.17,9.,6,.12)
        for i in range(5):
            p=[]
            for j in (i,i+1):
                X=x-j*1.37
                rad=.65-j*.08
                p.append([(X,y+rad*math.cos(k*math.pi/3.),8.8-.28*j+rad*math.sin(k*math.pi/3.)) for k in range(6)])
            joining('red' if i%2==0 else 'white',p[0],p[1],False)

def alpineWood():
    # Irregular groups leave open approaches and a clear sightline from the apron.
    r=random.Random(672944)
    centres=[(-789,-501,52),(-735,-301,30),(-600,377,54),(-411,524,35),(-333,751,36),
        (-65,417,56),(221,651,66),(411,421,28),(592,513,43),(837,246,48),(738,-403,39),
        (368,-582,46),(272,-788,37),(-88,-709,38),(-426,-496,38),(614,-255,23),
        (-142,-259,17),(-558,-202,18),(128,893,24),(-714,724,27)]
    def plant(x,y,h):
        z=height(x,y)
        # Low-poly conifers have irregular crowns, gaps and drooping skirts.
        foot=max(0.,z-2.25)
        trunk=ring(x,y,foot,h*.021,3)
        tip=ring(x,y,z+.63*h,h*.013,3)
        joining('bark',trunk,tip,False)
        size=r.uniform(.16,.29)
        base=r.choice(['pine','shade','wet','leaf'])
        middle=r.choice(['leaf','green','pine','moss'])
        if r.random()<.23:
            # Broader crowns on the sheltered slopes.
            radius=size*h*1.31
            q=ring(x,y,z+h*.38,radius*.62,5,r.uniform(-.26,.26))
            w=ring(x,y,z+h*.68,radius,5)
            w=[(a,b,c+r.uniform(-.07,.07)*h) for a,b,c in w]
            joining([base,middle,'leaf','green'],q,w,False)
            for j in range(5):
                face(middle,w[j-1],w[j],(x+.12*radius,y+.18*radius,z+h*.94))
            for j,shift in enumerate((-.64,.57)):
                cx=x+radius*shift
                cy=y+radius*(.31-.62*j)
                twigs=ring(cx,cy,z+h*(.47+.13*j),radius*.64,5,.61*j)
                for t in range(5):
                    face(middle if t%3 else base,twigs[t-1],twigs[t],(cx,cy,z+h*(.75+.12*j)))
                    face(base,twigs[t],twigs[t-1],(x,y,z+h*.36))
            return
        phase=r.uniform(0.,6.2)
        leanX,leanY=r.uniform(-.04,.04)*h,r.uniform(-.04,.04)*h
        for j in range(3):
            level=.16+.19*j
            radius=size*h*(1.-.207*j)
            crown=[]
            phase+=.7
            for k in range(8):
                angle=k*math.pi/4+phase+r.uniform(-.15,.15)
                rad=radius*r.uniform(.77,1.26)*(1. if k%2 else .67)
                crown.append((x+leanX*level+math.cos(angle)*rad,y+leanY*level+math.sin(angle)*rad,
                    z+h*(level+r.uniform(-.076,.09))))
            high=z+h*min(1.,.59+j*.22)
            for k in range(8):
                shade=base if (k+2*j)%5<2 or j==0 else middle
                face(shade,crown[k-1],crown[k],(x+leanX,y+leanY,high))
    def rock(x,y):
        z=height(x,y)
        axis=r.uniform(1.3,6.)
        low=ring(x,y,max(0.,z-axis*.61),axis,5,r.uniform(-1.,1.))
        top=ring(x+.22*axis,y,z+.49*axis,axis*.58,5)
        upper=[(a,b,c+r.uniform(0.,.43)*axis) for a,b,c in top]
        joining(['lichen','rock','stone','rock','stone'],low,upper)
    for cx,cy,countTrees in centres:
        for i in range(countTrees):
            x=r.gauss(cx,67.)
            y=r.gauss(cy,53.)
            if abs(x)>926 or abs(y)>924 or abs(y)<137:continue
            if -384<x<383 and -196<y<294:continue
            if x<820 and x> -786 and y>0 and y<243:continue
            if -59<x<173 and -470<y<0:continue
            if abs(x-330.)<93. and -332.<y< -157.:continue
            if height(x,y)>133.:
                continue
            if r.random()<.13:
                rock(x,y)
            else:
                heightFactor=clip((140.-height(x,y))/70.)
                plant(x,y,r.uniform(6.,19.)*(.64+.43*heightFactor))
    for i in range(96):
        x=r.uniform(-902.,902.)
        y=r.choice([-1,1])*r.uniform(458.,898.)
        if abs(x-64.)>157. and 36.<height(x,y)<145.:
            rock(x,y)

def generate(dest):
    dest.mkdir(parents=True,exist_ok=False)
    makeTexture(dest)
    baseMesh()
    runway()
    hangar(-190.,1,54.,39.,15.6,'oxide')
    hangar(-115.,2,54.,39.,15.6,'oxide')
    hangar(155.,3,54.,41.,17.1,'blue')
    hangar(225.,4,52.,41.,17.1,'blue')
    tower()
    lamps()
    fuelStore()
    alpineWood()
    def linear(channel):
        x=channel/255.
        return x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4
    materials=['newmtl FIELD','Kd 1 1 1','map_Kd runway.png']
    for key,colour in palette.items():
        triplet=' '.join(f'{linear(c):.7f}' for c in bytes.fromhex(colour))
        materials.extend(['newmtl '+key,'Kd '+triplet])
    (dest/'runway.mtl').write_text('\n'.join(materials)+'\n',encoding='utf-8')
    (dest/'霁岚机场.obj').write_text('\n'.join(out)+'\n',encoding='utf-8')

if __name__=='__main__':
    generate(Path(sys.argv[1]).resolve())
