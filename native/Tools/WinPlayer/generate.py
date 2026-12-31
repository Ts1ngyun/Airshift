"""Generate the Windows host from the same menu, camera, mesh and HUD sources.
Find sections by stable symbols and fail the build if a shared section changes."""
from pathlib import Path
import re,sys
here=Path(__file__).resolve().parent
mac=here.parent/'MacPreview'
sys.path.insert(0,str(mac))
import preview

def part(text,a,b):
    i=text.index(a)
    return text[i:text.index(b,i+len(a))]
def swap(text,a,b,new):
    return text.replace(part(text,a,b),new,1)
def read(name):return (mac/name).read_text(encoding='utf-8')
def put(folder,name,text):
    path=folder/name
    if not path.exists() or path.read_text(encoding='utf-8')!=text:
        path.write_text(text,encoding='utf-8',newline='\n')
def generate(out):
    out.mkdir(parents=True,exist_ok=True)
    preview.interface(out)
    s=(out/'Interface.inl').read_text(encoding='utf-8')
    s=swap(s,'        auto* alert=[[NSAlert','\n    }\n    void Activate','        return renameDialog(initial);')
    s=s.replace('#define PLATFORM_MAC 1','#define PLATFORM_MAC 0\n#define AIRSHIFT_DESKTOP_PLAYER 1')
    s=s.replace('AIRSHIFT_MAC_PLAYER','AIRSHIFT_DESKTOP_PLAYER').replace('WIN64    /    UE 5.9','WIN64    /    DIRECT3D 11')
    s=s.replace('#include "Canvas.h"','#include "WinCanvas.h"')
    s=s.replace('check(w>0&&h>0&&x>=0&&y>=0&&x+w<=ViewWidth+.01&&y+h<=ViewHeight+.01,"invalid hotspot");',
            'if(w<=0||h<=0||x>=ViewWidth||y>=ViewHeight||x+w<=0||y+h<=0)return;')
    assert not any(i in s for i in ['NSAlert','NSString','[NS','@"'])
    put(out,'Interface.inl',s)
    canvas=read('Canvas.h')
    s=canvas[:canvas.index('struct UTexture2D')]
    s=s.replace('int([NS(displayed()) length])','int(wide(displayed()).size())').replace('CGFloat','double')
    s=re.sub(r'    NSColor\\*.*\n','',s)
    s='\n'.join(line for line in s.splitlines() if 'NSColor' not in line)
    s+='\n#include "HudTexture.inl"\n'+part(canvas,'struct FWorld','struct AAirshiftHUD')+'} // namespace inspection\n'
    put(out,'WinHudTypes.inl',s)
    coat=read('Livery.h')
    coat=swap(coat,'    Tex pixels=nil;','\n};\nstruct Design','''    Tex pixels;
    std::vector<unsigned char> png;
    double ratio=1.;
    double aspect()const{return ratio;}''')
    coat=swap(coat,'        auto* d=[MTLTextureDescriptor','        std::vector<std::uint16_t> grid','''        std::vector<D3D11_SUBRESOURCE_DATA> rows(sides);
        std::vector<std::uint16_t> layers(sides*n*n);
''')
    coat=swap(coat,'            [next replaceRegion','    double decalWidth','''            auto* dst=layers.data()+f*n*n;std::copy(grid.begin(),grid.end(),dst);
            rows[f]={dst,n*2,n*n*2};
        }
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=desc.Height=n;desc.MipLevels=1;desc.ArraySize=sides;
        desc.Format=DXGI_FORMAT_R16_UNORM;desc.SampleDesc.Count=1;
        desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        Com<ID3D11Texture2D> atlas;
        dx(gpu->CreateTexture2D(&desc,rows.data(),&atlas),"涂装遮罩");
        dx(gpu->CreateShaderResourceView(atlas.Get(),nullptr,depth.ReleaseAndGetAddressOf()),"涂装遮罩视图");
    }
''')
    coat=swap(coat,'    Tex fallback=nil','        for(int k=0;k<fleet;++k)shape[k].measure','''    void setup(ID3D11Device*,const FlightModels& models){
''')
    coat=coat[:coat.index('    void bind(')]+'};\n} // namespace air_livery\n'
    coat=coat.replace('id<MTLDevice>','ID3D11Device*').replace('=nil','{}')
    put(out,'WinLivery.inl',coat)
    mm=read('Preview.mm')
    scene=part(mm,'    void body(','    // Tile-local storage')
    scene+='    void scene(bool hangar,double fraction){\n        constexpr bool cutout=false;\n        const bool indoor=hangar;\n'
    scene+=part(mm,'        const Unit displayed=','        [pass setFragmentBytes:&u length:sizeof(u) atIndex:0];')
    scene=scene.replace('cutout&&has("roster")?Drills::type(scene.back()-\'0\'):\n                             ','')
    scene=scene.replace('hangar||(cutout&&!has("roster"))','hangar')
    assert 'has("' not in scene
    scene+='''        int slot=0;
        for(const char* key:{"Cumulus","Granite","Meadow","Drift","Tide","Asphalt","Slope","SolarMask","AircraftMask"})
            bindTexture(slot++,maps.at(key));
        if(personalSun&&!indoor)bindTexture(7,personalSun);
'''
    scene+=part(mm,'        if(indoor){render(hall.room);','        [pass endEncoding];')
    scene+='        c=unposed;\n    }\n'
    scene=scene.replace('const Unit displayed=indoor&&','const Unit displayed=indoor&&studioBody>=0?air_livery::units[studioBody]:indoor&&')
    scene=scene.replace('deckFrame.place(c,models,displayed,aspect);','if(studioBody>=0)inspectPaint(aspect);else deckFrame.place(c,models,displayed,aspect);')
    scene=scene.replace('if(indoor){render(hall.room);','if(indoor&&studioBody<0){render(hall.room);')
    scene=scene.replace('for(auto& piece:world)render(piece,','for(auto& piece:world)if(studioBody<0||piece.texture=="Sky")render(piece,')
    assert 'inspectPaint(aspect)' in scene and 'air_livery::units[studioBody]' in scene
    put(out,'WinScene.inl',scene)
    init=part(mm,'        string err;\n        if(!game.load','        auto cmd=[queue commandBuffer]')
    init=init.replace('initial=pilot;','').replace('livery.setup(gpu,models);','livery.setup(gpu.Get(),models);')
    init+=part(mm,'        for(string name:{"Cumulus"','            auto t=texture(x,y,MTLPixelFormatBGRA8Unorm')
    init+='            maps[name]=rgba(x,y,data.data(),DXGI_FORMAT_B8G8R8A8_UNORM,name!="SolarMask");\n        }\n'
    put(out,'WinLoad.inl',init)
    detail=read('MapDetail.inl')
    tables=part(detail,'    struct MapCell','    Tex blocks(')
    tables=tables.replace('id<MTLBuffer> params=nil,table=nil;','std::vector<Channels> rows;')
    tables+=part(detail,'    void readDetail(','        if(!gpu.supportsBCTextureCompression)return;')
    tables+=part(detail,'        try{\n            DataStream hdr','        auto program=pipeline(painted?')
    tables=swap(tables,'                    piece.vertices=[gpu','                    check(*std::max_element','''                    piece.v.resize(n);piece.i.resize(piece.count);
                    src.take(piece.v.data(),bytes);src.take(piece.i.data(),len);
                    auto* index=piece.i.data();
''')
    tables=tables.replace('m.slots=nil;m.ambient=nil;','m.draws.clear();')
    tables+='''        u.eyeOffset=vec(-c.pos);u.origin={0,0,0,1};u.x={1,0,0,0};u.y={0,1,0,0};u.z={0,0,1,0};
        use(painted?"PracticeMapped":"PracticeStructure");
'''
    tables+=part(detail,'        const double tx=','                const float coverage[]')
    tables+='''                const F4 coverage{first,last,0,0};
                constants(2,coverage);
                const auto& mesh=cell.level[band];
                drawCell(mesh,painted);
'''
    tables+=detail[detail.index('                fine.visible[band]++'):]
    put(out,'WinGrid.inl',tables)
    practice=read('PracticeSurface.inl')
    sync=part(practice,'    void syncMap()', '        auto cmd=[queue commandBuffer];')
    sync=sync.replace('personalSun=nil;','personalSun.Reset();')
    sync+=part(practice,'        userTextures["MapLab_Color"]','            auto tex=texture(map.width')
    sync+='''            userTextures[map.name]=rgba(map.width,map.height,map.rgba.data());
        }
        for(auto& cell:fine.cells)for(auto& mesh:cell.level)uploadCell(mesh);
        bakeShadow();
    }
'''
    put(out,'WinMapSync.inl',sync)
    bridge(out)
    from model_parts import emit
    emit(out,read,part,put)


def bridge(out):
    png=(here.parent/'Workshop'/'Paint.mm').read_text(encoding='utf-8')
    put(out,'PngChecks.inl',part(png,'    require(size>44','    Ref<CGImageSourceRef> input'))
    publish=read('DeckPublish.h')
    publish=swap(publish,'inline fs::path tool(){','inline string repository','''inline fs::path tool(){
    auto file=knownFolder(FOLDERID_ProgramFiles)/"GitHub CLI"/"gh.exe";
    return plain(file)&&plain(file.parent_path(),true)?file:fs::path();
}
''').replace('strcasecmp(','_stricmp(')
    publish=publish.replace('(stage/item.file).string()','pathText(stage/item.file)').replace('(stage/"submission.json").string()','pathText(stage/"submission.json")')
    publish=publish[:publish.index('#ifdef AIRSHIFT_DECK_QA')]+'''#include "Gh.inl"
} // namespace air_deck::publishing
'''
    put(out,'WinPublish.inl',publish.replace('#include "DeckState.h"',''))
    m=read('DeckWorkshop.h').replace('#include "DeckPublish.h"','#include "WinPublish.inl"')
    m=swap(m,'    auto titleText=NS(title);','    require(title.front()', '''    auto titleText=wide(title);
    require(!titleText.empty()&&!iswspace(titleText.front())&&!iswspace(titleText.back())&&
            std::none_of(titleText.begin(),titleText.end(),[](wchar_t c){return iswcntrl(c)||c==0x2028||c==0x2029;}),
            "请去掉标题中的控制字符及首尾空格。");
''')
    m=m.replace('@autoreleasepool {','{').replace('air_maplab::readChecked','air_packs::doc::read')
    put(out,'WinMarket.inl',m)
    deck=read('FlightDeck.h')
    run=part(deck,'    auto action=text(a,"action",32);','-(void)userContentController:')
    run=swap(run,'#ifdef AIRSHIFT_DECK_QA','    if(action=="ready")','')
    run=run.replace('!web.window.attachedSheet','!modal').replace('live->video.deckFrame','video.deckFrame')
    run=run.replace('live->installer.busy()','installer.busy()')
    run=swap(run,'            [NSWorkspace.sharedWorkspace activateFile','            return {{"ok",true}};','            openFolder(b.folder);\n')
    run=swap(run,'            auto link=[NSURLComponents','            return {{"ok",true}};','            contact(a);\n')
    run=run.replace('[self openPicker]','askFiles()').replace('[self savePanel:j]','askOutput(j)')
    run=run.replace('DeckHot::','Hot::').replace('DeckJob j;','Job j;')
    run=run.replace('if(action=="paint"){r.Activate(Hot::Livery);}', 'if(action=="paint"){r.RequestLivery=true;}')
    run=run.replace('if(action=="maplab"){r.Activate(Hot::MapLab);}', 'if(action=="maplab"){r.RequestMap=true;}')
    put(out,'WinBridge.inl',run)
    tick=part(deck,'    try{\n        auto result=market.task.get();','-(BOOL)tick{')
    tick=tick.replace('live->video','video').replace('DeckJson','Json').replace('[self emit:result.meta];','emit(result.meta);').replace('[self emit:event];','emit(event);')
    put(out,'WinMarketApply.inl',tick)
if __name__=='__main__':generate(Path(sys.argv[1]))
