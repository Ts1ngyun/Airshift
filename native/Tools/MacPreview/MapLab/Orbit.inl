// SceneKit is only a viewer. No scenes, resource locators or scripts are loaded.
namespace air_maplab::ui {
SCNVector3 inScene(Vec3 p){return SCNVector3Make(float(p.y),float(p.z),float(-p.x));}
struct OrbitVertex {float x,y,z,nx,ny,nz,u,v,r,g,b;};
float linearComponent(double encoded){
    const auto c=clamp(encoded,0.,255.)/255.;
    return float(c<=.04045?c/12.92:std::pow((c+.055)/1.055,2.4));
}
OrbitVertex orbitVertex(Vec3 point,Vec3 normal,Vec3 tint,float u=0.,float v=0.){
    auto p=inScene(point),n=inScene(normal);
    return {float(p.x),float(p.y),float(p.z),float(n.x),float(n.y),float(n.z),u,v,linearComponent(tint.x),linearComponent(tint.y),linearComponent(tint.z)};
}
void addSurface(SCNNode* parent,NSData* data,NSData* index,NSImage* texture){
    auto source=[&](SCNGeometrySourceSemantic semantic,size_t width,size_t offset){
        return [SCNGeometrySource geometrySourceWithData:data semantic:semantic vectorCount:data.length/sizeof(OrbitVertex)
             floatComponents:YES componentsPerVector:width bytesPerComponent:sizeof(float) dataOffset:offset dataStride:sizeof(OrbitVertex)];
    };
    auto vertices=@[source(SCNGeometrySourceSemanticVertex,3,offsetof(OrbitVertex,x)),
        source(SCNGeometrySourceSemanticNormal,3,offsetof(OrbitVertex,nx)),source(SCNGeometrySourceSemanticTexcoord,2,offsetof(OrbitVertex,u)),
        source(SCNGeometrySourceSemanticColor,3,offsetof(OrbitVertex,r))];
    SCNGeometryElement* faces=[SCNGeometryElement geometryElementWithData:index primitiveType:SCNGeometryPrimitiveTypeTriangles
                                                             primitiveCount:index.length/(3*sizeof(uint32_t)) bytesPerIndex:sizeof(uint32_t)];
    auto geometry=[SCNGeometry geometryWithSources:vertices elements:@[faces]];
    auto mat=[SCNMaterial material];mat.lightingModelName=SCNLightingModelLambert;mat.doubleSided=YES;
    mat.diffuse.contents=texture?(id)texture:(id)NSColor.whiteColor;
    mat.diffuse.wrapS=mat.diffuse.wrapT=SCNWrapModeRepeat;
    mat.diffuse.mipFilter=SCNFilterModeLinear;
    geometry.materials=@[mat];[parent addChildNode:[SCNNode nodeWithGeometry:geometry]];
}
void addImported(SCNNode* parent,const Ground& g){
    NSMutableDictionary<NSString*,NSImage*>* textures=[NSMutableDictionary new];
    for(const auto& t:g.mesh->textures)textures[ns(t.name)]=makeImage(t.rgba.data(),t.width,t.height);
    for(const auto& m:g.mesh->meshes)@autoreleasepool{
        auto v=[NSMutableData dataWithLength:m.vertices.size()*sizeof(OrbitVertex)];
        auto out=static_cast<OrbitVertex*>(v.mutableBytes);
        ensure(out!=nullptr,"3D 预览内存不足。");
        for(const auto& a:m.vertices)*out++=orbitVertex(posOf(a),normOf(a),srgb(a.color),a.u,a.v);
        auto idx=[NSMutableData dataWithBytes:m.indices.data() length:m.indices.size()*sizeof(uint32_t)];
        auto triangles=static_cast<uint32_t*>(idx.mutableBytes);
        ensure(triangles!=nullptr,"3D 预览内存不足。");
        for(size_t i=0;i<m.indices.size();i+=3)std::swap(triangles[i+1],triangles[i+2]);
        addSurface(parent,v,idx,textures[ns(m.texture)]);
    }
}
void addStock(SCNNode* parent,const Ground& g,NSImage* image){
    constexpr int rows=241,cols=193;
    auto v=[NSMutableData dataWithLength:rows*cols*sizeof(OrbitVertex)];
    auto idx=[NSMutableData dataWithLength:(rows-1)*(cols-1)*6*sizeof(uint32_t)];
    auto out=static_cast<OrbitVertex*>(v.mutableBytes);
    auto triangles=static_cast<uint32_t*>(idx.mutableBytes);
    for(int i=0;i<rows;++i)for(int j=0;j<cols;++j){
        const auto u=j/(cols-1.),t=i/(rows-1.),x=(1.-t*2.)*g.halfX,y=(2.*u-1.)*g.halfY;
        const Vec3 p{x,y,g.land->floor(x,y)};
        const auto n=Vec3{g.land->floor(x-8.,y)-g.land->floor(x+8.,y),g.land->floor(x,y-8.)-g.land->floor(x,y+8.),16.}.unit();
        *out++=orbitVertex(p,n,{255.,255.,255.},float(u),float(t));
        if(i+1<rows&&j+1<cols){
            const auto a=uint32_t(i*cols+j);
            for(auto k:{a,a+cols,a+1,a+cols,a+cols+1,a+1})*triangles++=k;
        }
    }
    addSurface(parent,v,idx,image);
}
void addMarker(SCNNode* parent,Vec3 p,double size,int hue,bool selected){
    auto material=[SCNMaterial material];material.diffuse.contents=color(hue);
    material.lightingModelName=SCNLightingModelConstant;
    auto cap=[SCNSphere sphereWithRadius:size*(selected?1.35:1.)];cap.segmentCount=12;cap.firstMaterial=material;
    auto pin=[SCNNode nodeWithGeometry:cap];
    pin.position=inScene(p+Vec3{0.,0.,size*4.});[parent addChildNode:pin];
    auto shaft=[SCNCylinder cylinderWithRadius:size*.17 height:size*4.];shaft.radialSegmentCount=6;shaft.firstMaterial=material;
    auto stem=[SCNNode nodeWithGeometry:shaft];stem.position=inScene(p+Vec3{0.,0.,size*2.});[parent addChildNode:stem];
}
void addTrace(SCNNode* parent,const Ground& g,const MapRoute& route,double radius,int tint){
    const size_t n=route.points.size();if(n<2)return;
    vector<SCNVector3> positions;
    vector<uint32_t> indices;
    for(size_t i=1;i<n+size_t(route.loop&&n>2);++i){
        auto a=route.points[i-1],b=route.points[i%n];
        // Sample at most 16 points per leg. Editing uses exact 2D coordinates.
        int steps=std::clamp(int((b-a).length()/std::max(8.,radius)),1,g.custom()?1:16);
        for(int j=i==1?0:1;j<=steps;++j){
            Vec3 v=mix(a,b,double(j)/steps);if(!g.custom())v.z=g.sample(v.x,v.y);
            v.z+=radius*1.2;
            if(!positions.empty()){indices.push_back(uint32_t(positions.size()-1));indices.push_back(uint32_t(positions.size()));}
            positions.push_back(inScene(v));
        }
    }
    auto verts=[SCNGeometrySource geometrySourceWithVertices:positions.data() count:positions.size()];
    auto data=[NSData dataWithBytes:indices.data() length:indices.size()*sizeof(uint32_t)];
    auto element=[SCNGeometryElement geometryElementWithData:data primitiveType:SCNGeometryPrimitiveTypeLine primitiveCount:indices.size()/2 bytesPerIndex:4];
    auto geometry=[SCNGeometry geometryWithSources:@[verts] elements:@[element]];
    auto mat=[SCNMaterial material];mat.lightingModelName=SCNLightingModelConstant;mat.diffuse.contents=color(tint);
    geometry.firstMaterial=mat;[parent addChildNode:[SCNNode nodeWithGeometry:geometry]];
}
SCNView* buildOrbit(Editor& e,NSImage* chart){
    const auto& g=e.ground();
    auto window=[[SCNView alloc]initWithFrame:e.map options:@{SCNViewOptionPreferredRenderingAPI:@(SCNRenderingAPIMetal)}];
    ensure(window!=nil,"当前设备无法创建 3D 预览。");
    auto scene=[SCNScene scene];scene.background.contents=color(ink);const auto root=scene.rootNode;
    if(g.custom())addImported(root,g);else addStock(root,g,chart);
    const double radius=std::max({g.halfX,g.halfY,g.height*.58,.5}),bead=radius*.013;
    const auto& p=e.plan();
    addMarker(root,p.start,bead,sky,e.selected<0);
    int id=0;
    for(const auto& r:p.routes){
        const auto tint=hue(typeOf(r.kind));
        addMarker(root,r.points.front(),bead,tint,e.selected==id++);
        addTrace(root,g,r,bead,tint);
    }
    auto light=[SCNNode node];light.light=[SCNLight light];
    light.light.type=SCNLightTypeAmbient;light.light.intensity=610.;light.light.color=color(0xc8e4f7);
    [root addChildNode:light];
    auto sun=[SCNNode node];sun.light=[SCNLight light];sun.light.type=SCNLightTypeDirectional;
    sun.light.intensity=950.;sun.light.color=color(0xfff2de);sun.position=inScene({-radius,-.65*radius,1.9*radius});
    [sun lookAt:SCNVector3Zero];[root addChildNode:sun];
    auto camera=[SCNNode node];camera.camera=[SCNCamera camera];camera.camera.fieldOfView=42.;
    camera.camera.zNear=std::max(.01,radius*.00035);camera.camera.zFar=radius*64.;
    const auto target=Vec3{0.,0.,g.height*.28};
    const double zoom=std::max(1.,e.map.size.height/std::max(1.,e.map.size.width));
    camera.position=inScene(target+Vec3{-2.35,-1.65,2.05}*radius*zoom);
    [camera lookAt:inScene(target)];[root addChildNode:camera];
    window.scene=scene;window.pointOfView=camera;window.backgroundColor=color(ink);
    window.allowsCameraControl=YES;window.defaultCameraController.target=inScene(target);
    window.defaultCameraController.automaticTarget=NO;
    window.defaultCameraController.inertiaEnabled=NO;
    window.defaultCameraController.interactionMode=SCNInteractionModeOrbitTurntable;
    window.antialiasingMode=SCNAntialiasingModeMultisampling2X;
    window.preferredFramesPerSecond=45;window.rendersContinuously=NO;
    return window;
}
} // namespace air_maplab::ui
