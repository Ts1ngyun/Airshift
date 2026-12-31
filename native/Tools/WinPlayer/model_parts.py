"""Reuse the geometry validator, ufbx importer, glTF maths and vertex loops."""
def emit(out,read,part,put):
    geo=read("MapLab/ImportGeometry.inl")
    g=read("MapLab/ImportGLTF.inl")
    code=part(read("MapLab/LocalFiles.inl"),"constexpr size_t MiB","NSString* ns(")
    code+=part(read("MapLab/LayoutIO.inl"),"void validateGeometry(","string fingerprint(")
    code+=part(geo,"struct ImportSettings","Image decodeTexture(")
    code+='#include "ModelFiles.inl"\n'
    code+=part(geo,"struct Builder","NSData* objMtl")
    code+=geo[geo.index("void importUfbx("):]
    for a,b in [
        ("utf(cleanName(ns(file.stem().string())))","label(file)"),
        ("@autoreleasepool ",""),("NSData* __attribute__((objc_precise_lifetime)) mtl=nil;", "Blob mtl;"),
        ("NSData* raw","const Blob& raw"),("NSData* data","auto data"),("->NSData*", "->Blob"),
        ("if(mtl)cfg.obj_mtl_data={mtl.bytes,mtl.length};","if(!mtl.empty())cfg.obj_mtl_data={mtl.data(),mtl.size()};"),
        ("raw.bytes,raw.length","raw.data(),raw.size()"),("ns(relative)","relative"),
        ("MapLayoutPtr finish(", "std::shared_ptr<MapLayout> finish(")]:
        assert a in code,a
        code=code.replace(a,b)
    gl=part(g,"struct Affine","struct Reader {").replace("NSDictionary* node","const J& node")
    for key in ("translation","matrix","rotation","scale"):
        gl=gl.replace(f'if(node[@"{key}"])',f'if(node.contains("{key}"))').replace(f'node[@"{key}"]',f'field(node,"{key}")')
    gl+= '#include "ModelGL.inl"\n'
    gl+=part(g,"        ensure(pos.channels","    void node(")
    gl+='''    void node(size_t key,const Affine& parent,int depth){
        ensure(depth<=96&&visited.insert(key).second,"glTF 层级循环引用或嵌套过深。");
        const auto& n=nodes.at(key);auto world=parent.combine(Affine::of(n));
        ensure(world.origin.valid()&&std::isfinite(world.det()),"glTF 节点变换超出范围。");
        if(n.contains("mesh")){
            const auto& m=meshes.at(idx(n.at("mesh"),meshes.size()));
            ensure(!field(n,"extensions").contains("EXT_mesh_gpu_instancing"),"请将实例烘焙到静态模型。");
            for(auto& p:items(m,"primitives",maxRecords))primitive(p,world);
        }
        for(auto& x:items(n,"children",maxRecords,true))node(idx(x,nodes.size()),world,depth+1);
    }
};
} // gl
'''
    code+='#include "ModelGLTypes.inl"\n'+gl
    assert not any(x in code for x in ["NSData","NSString",'@"',"__attribute__","@autoreleasepool"])
    put(out,"WinModel.inl",code)
