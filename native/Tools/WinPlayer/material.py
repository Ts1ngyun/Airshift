"""Compile the shared Space Center material table for D3D11 shader model 5.

Each batch binds its 15 optional maps to fixed SRV slots. A material may refer
to any source image. This keeps full textures without requiring descriptor
indexing, which is absent on many D3D11 cards.
"""
import re

def surface_code(here):
    scene=(here/'Scene.metal').read_text()
    mat=scene[scene.index('struct SurfaceInk'):scene.index('struct InkBank')]
    mat+='cbuffer CloseMaterial:register(b3){SurfaceInk ink;};\n'
    s=(here/'SurfaceBank.metal').read_text()
    mat+=s[:s.index('inline float4 surfacePage')]
    for index in range(15):
        mat+='Texture2D ink%d:register(t%d);\n'%(index,index+16)
    c=s[s.index('inline SurfaceSample getSurface'):]
    c=c.replace('constant InkBank& bank,device const SurfaceInk& entry,','SurfaceInk entry,')
    c=c.replace('mix(','lerp(').replace('float2(1.f)','float2(1.f,1.f)').replace('float3(1.f)','float3(1.f,1.f,1.f)').replace('float3(0.f)','float3(0.f,0.f,0.f)')
    c=c.replace('float4 pack=', 'float4 masks=').replace('pack.rgb','masks.rgb').replace('pack.a','masks.a')
    c=c.replace('float3 packed=', 'float3 packed=')
    def bind(m):
        index=['base','second','third','extras'].index(m[1])*4+'xyzw'.index(m[2])
        gain=m[3]
        return f'ink{index}.SampleGrad(campusRepeat,coord*{gain},gx*{gain},gy*{gain})'
    c=re.sub(r'surfacePage\(bank,entry\.(\w+)\.([xyzw]),coord,gx,gy,([.0-9fxyzw]+)\)',bind,c)
    assert 'surfacePage(' not in c
    return mat+c.replace('inline SurfaceSample','SurfaceSample')

def mapped(c):
    c=c.replace('sections[faceID]', 'ink.base.x')
    c=c.replace('getSurface(bank,layers[instanceID],','getSurface(ink,')
    c=c.replace('SurfaceSample coat={};','SurfaceSample coat=(SurfaceSample)0;')
    c=c.replace('i.rest.x','i.col.a')
    return re.sub(r'float3\((\.[0-9]+)\)',r'float3(\1,\1,\1)',c)
