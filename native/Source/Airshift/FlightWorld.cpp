#include "FlightWorld.h"
#include "Sim/Panel.h"
#include "AirshiftGameMode.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture2D.h"
#include "ProceduralMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHI.h"

namespace {
using Mesh=UProceduralMeshComponent;
struct FMeshBuffer {
    TArray<FVector> Position,Normal;
    TArray<FVector2D> Uv;
    TArray<FColor> Color;
    TArray<FProcMeshTangent> Tangent;
    TArray<int32> Index;
    void Pack(const std::vector<air::Vertex>& Points){
        const int32 Size=int32(Points.size());
        Position.Reset(Size);Normal.Reset(Size);Uv.Reset(Size);Color.Reset(Size);
        for(const auto& V:Points){
            Position.Emplace(100.*V.x,100.*V.y,100.*V.z);
            Normal.Emplace(V.nx,V.ny,V.nz);
            Uv.Emplace(V.u,V.v);
            const uint32 C=V.color;
            Color.Emplace(uint8(C),uint8(C>>8),uint8(C>>16),uint8(C>>24));
        }
    }
    void Send(Mesh* Dest,const air::Surface& Shape){
        if(Shape.indices.empty()){
            if(Dest->IsVisible())Dest->SetVisibility(false);
            return;
        }
        Pack(Shape.vertices);
        Index.Reset(int32(Shape.indices.size()));
        // The range stores cross(B-A,C-A) along the normal. UE renders clockwise fronts.
        for(size_t K=0;K<Shape.indices.size();K+=3){
            Index.Add(int32(Shape.indices[K]));Index.Add(int32(Shape.indices[K+2]));Index.Add(int32(Shape.indices[K+1]));
        }
        Dest->CreateMeshSection(0,Position,Index,Normal,Uv,Color,Tangent,false);
        if(!Dest->IsVisible())Dest->SetVisibility(true);
    }
};
air::Surface Skydome(){
    air::Surface Out;
    Out.texture="Sky";
    // The angle to the eye is computed per pixel. A closed cube avoids pole seams.
    for(int K=0;K<8;++K)Out.vertices.push_back({K&1?25000.f:-25000.f,K&2?25000.f:-25000.f,K&4?25000.f:-25000.f});
    Out.indices={0,1,2,2,1,3,4,6,5,6,7,5,0,4,1,4,5,1,2,3,6,3,7,6,0,2,4,2,6,4,1,5,3,3,5,7};
    return Out;
}
UTexture2D* SurfaceTexture(AAirshiftPawn* Owner,const std::vector<uint32_t>& Pixels,int Width,int Height,bool Clamp,bool Linear=false){
    UTexture2D* Map=UTexture2D::CreateTransient(Width,Height,PF_R8G8B8A8,NAME_None,
        TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels.data()),int64(Pixels.size())*4));
    Map->SRGB=!Linear;
    Map->Filter=TF_Bilinear;
    Map->NeverStream=true;
    if(Clamp){Map->AddressX=TA_Clamp;Map->AddressY=TA_Clamp;}
    Map->UpdateResource();
    Owner->Resources.Add(Map);
    return Map;
}
air::Transform Pivot(const air::Part& Part,double Value){
    const auto Q=air::Quat::axis(Part.axis,Value);
    return {Part.pivot-Q.rotate(Part.pivot),Q};
}
}
bool FFlightWorld::Initialize(AAirshiftPawn* Pawn,air::RangeSession& Game,const FString& Content,FString& Error){
    Owner=Pawn;
    BodyCheck=FParse::Param(FCommandLine::Get(),TEXT("AirshiftTest"))
        &&FParse::Param(FCommandLine::Get(),TEXT("AirshiftBodyCheck"));
    std::string Failure;
    if(!Models.load(std::filesystem::path(*Content),Failure)){Error=FlightString(Failure);return false;}
    for(std::string Label:{"Sky","Ground","Cliff","Water","Road","Runway","Trees","Scenery","Metal",
                          "Hull","Alloy","Glass","Screen","Shell","Flame","Vapor","Gauge"}){
        if(Label=="Gauge"&&!BodyCheck)continue;
        const FString Asset=TEXT("/Game/Frost/M_")+FlightString(Label);
        auto* M=LoadObject<UMaterialInterface>(nullptr,*(Asset+TEXT(".M_")+FlightString(Label)));
        if(!M){Error=TEXT("Missing material ")+Asset;return false;}
        Owner->Resources.Add(M);Library[Label]=M;
    }
    using Panel=air::Panel;
    DarkGlass=SurfaceTexture(Owner,Panel::blankGlass(),Panel::Width,Panel::Height,true);
    MapData.atlas=Game.mapImage(air::Chart::atlasSide);
    Chart=SurfaceTexture(Owner,MapData.atlas,air::Chart::atlasSide,air::Chart::atlasSide,true);
    Radar=SurfaceTexture(Owner,MapData.disc,air::Chart::side,air::Chart::side,true);
    LossAA=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Frost/Paint/aaqu.aaqu"));
    LossLock=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Frost/Paint/ddlx.ddlx"));
    if(LossAA)Owner->Resources.Add(LossAA);
    if(LossLock)Owner->Resources.Add(LossLock);
    for(int N=0;N<21;++N){
        const auto Path=FString::Printf(TEXT("/Game/Frost/Paint/Deck%02d.Deck%02d"),N,N);
        Artwork[N]=LoadObject<UTexture2D>(nullptr,*Path);
        if(!Artwork[N]){Error=TEXT("Missing hangar art ")+Path;return false;}
        Owner->Resources.Add(Artwork[N]);
    }
    auto Dynamic=[&](const std::string& Label){
        auto* MID=UMaterialInstanceDynamic::Create(Library.at(Label),Owner);
        Owner->Resources.Add(MID);return MID;
    };
    auto Texture=[&](const std::string& Surface)->UTexture2D*{
        const FString Base=FlightString(Surface);
        auto* T=LoadObject<UTexture2D>(nullptr,*(TEXT("/Game/Frost/Paint/")+Base+TEXT(".")+Base));
        if(!T)Error=TEXT("Missing paint texture ")+Base;
        else if(Surface.starts_with("F35N_")||Surface.starts_with("Finish")||Surface.starts_with("Surface_")){
            // Procedural mesh draws do not have baked per-section texture
            // streaming density. Keep the four pilot liveries sharp up close.
            T->bForceMiplevelsToBeResident=true;
        }
        return T;
    };
    for(const auto& Entry:Models.all()){
        for(const auto& Part:Entry.second.parts){
            const std::string& Id=Part.geo.texture;
            if(Paint.contains(Id)||Id=="Glass"||Id=="Scenery"||Id=="Metal")continue;
            const bool Jet=Id=="F35N_0"||Id=="F35N_2";
            auto* MID=Dynamic(Id=="Panel"?"Screen":Jet?"Alloy":"Hull");
            MID->SetTextureParameterValue(TEXT("Paint"),Id=="Panel"?DarkGlass:Texture(Id));
            if(Jet){
                const std::string Prefix=Id=="F35N_0"?"Finish0_":"Finish2_";
                MID->SetTextureParameterValue(TEXT("Finish"),Texture(Prefix+"specular"));
                MID->SetTextureParameterValue(TEXT("Bump"),Texture(Prefix+"normal"));
            }
            if(!Error.IsEmpty())return false;
            Paint[Id]=MID;
        }
    }
    SeaMI=Dynamic("Water");SkyMI=Dynamic("Sky");
    constexpr int MaskSize=air::AirShadow::side;
    ShadowTexture=SurfaceTexture(Owner,std::vector<uint32_t>(MaskSize*MaskSize,0),MaskSize,MaskSize,true,true);
    for(auto& Receiver:Paint)if(Receiver.first!="Panel"){
        Receiver.second->SetTextureParameterValue(TEXT("AircraftMask"),ShadowTexture);
        Receiver.second->SetScalarParameterValue(TEXT("AircraftZoom"),0.f);
    }
    for(const std::string Key:{"Ground","Cliff","Runway","Road","Water","Scenery","Metal","Trees"}){
        auto* Instance=Key=="Water"?SeaMI:Dynamic(Key);
        Instance->SetTextureParameterValue(TEXT("AircraftMask"),ShadowTexture);
        Instance->SetVectorParameterValue(TEXT("AircraftAnchor"),FLinearColor(0,0,0,0));
        Instance->SetScalarParameterValue(TEXT("AircraftZoom"),0.f);
        Receivers[Key]=Instance;
    }
    Sky=Create(Skydome(),SkyMI);
    SetTerrain(Game.terrain,Game.opt.quality);
    Shell=Create({},Library.at("Shell"));
    Vapor=Create({},Library.at("Vapor"));Vapor->SetTranslucentSortPriority(1);
    Flame=Create({},Library.at("Flame"));Flame->SetTranslucentSortPriority(2);
    return true;
}
UMaterialInterface* FFlightWorld::Material(const std::string& Key){
    if(const auto It=Receivers.find(Key);It!=Receivers.end())return It->second;
    if(const auto It=Library.find(Key);It!=Library.end())return It->second;
    if(const auto It=Paint.find(Key);It!=Paint.end())return It->second;
    return Library.at("Scenery");
}
Mesh* FFlightWorld::Create(const air::Surface& Shape,UMaterialInterface* Brush){
    auto* Part=NewObject<Mesh>(Owner);
    Owner->AddInstanceComponent(Part);
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
    Part->bUseAsyncCooking=false;
    Part->SetMaterial(0,Brush?Brush:Material(Shape.texture));
    FMeshBuffer Scratch; Scratch.Send(Part,Shape);
    Part->RegisterComponent();
    ++NumSections;
    return Part;
}
void FFlightWorld::SetTerrain(const air::Terrain& Terrain,int Quality){
    if(Tier==Quality+4*Terrain.variant())return;
    Tier=Quality+4*Terrain.variant();
    for(auto* Piece:Coast){Piece->DestroyComponent();--NumSections;}
    Coast.clear();
    auto Ground=Terrain.build(Quality);
    for(auto& Tile:Ground)if(!Tile.indices.empty())Coast.push_back(Create(Tile));
}
void FFlightWorld::FGroup::Show(bool Value){
    if(Value==Shown)return;
    Shown=Value;
    for(auto* Part:Parts)if(Part)Part->SetVisibility(Value);
}
void FFlightWorld::Destroy(FGroup& Group){
    for(auto* Part:Group.Parts)if(Part){Part->DestroyComponent();--NumSections;}
    Group=FGroup{};
}
void FFlightWorld::ShowModel(int Id,const air::Model* Model,air::Transform Root,const air::Motion& Motion,
                             bool Inside,const air::Vec3* LookAt){
    if(!Model)return;
    FGroup& Group=Groups[Id];
    if(Group.Source!=Model){
        Destroy(Group);
        Group.Source=Model;
        for(const auto& Piece:Model->parts){
            // Isolate the unmodified exterior fuselage for backbuffer measurements.
            // Use the usual model transform and view projection on every rendered frame.
            if(BodyCheck&&Id<0){
                // fleet.py preserves the ASUE viewer's body_0, body_1, ...
                // labels. Omit spinning blades, hubs and actuated nacelles.
                const bool HullPiece=Piece.geo.name=="body"||Piece.geo.name.starts_with("body_");
                Group.Parts.push_back(Id==-1&&HullPiece?Create(Piece.geo,Library.at("Gauge")):nullptr);
                continue;
            }
            // The canopy shell exists on the exterior. A second layer at the eye would tint the sight.
            Group.Parts.push_back(Inside&&Piece.geo.texture=="Glass"?nullptr:Create(Piece.geo));
        }
        Group.Shown=true;
    }
    Group.Stamp=Serial;
    Group.Show(true);
    const auto* Turret=LookAt?Model->find("turret"):nullptr;
    air::Transform Base;
    double Aim=0.;
    if(Turret){
        const auto To=Root.rot.conj().rotate(*LookAt-Root.pos)-Turret->pivot;
        Base=Pivot(*Turret,std::atan2(To.y,To.x));
        Aim=air::clamp(std::atan2(To.z,std::hypot(To.x,To.y)),-.14,1.42);
        if(Model==Models.airframe(air::Unit::AA))
            Aim=air::clamp(std::atan2(To.z,std::hypot(To.x,To.y)),-25.*air::rad,80.*air::rad);
    }
    const bool Crushing=Id==-1&&DamagedAirframe!=nullptr;
    for(size_t N=0;N<Model->parts.size();++N){
        const auto& Piece=Model->parts[N];
        auto* Component=Group.Parts[N];
        if(!Component)continue;
        auto Pose=Model->pose(Piece,Motion);
        if(Turret&&Piece.geo.name.starts_with("turret"))Pose=Base;
        if(Turret&&Piece.geo.name=="barrel")Pose=Base*Pivot(Piece,Aim);
        const auto World=Root*Pose;
        Component->SetWorldTransform(FTransform(FlightRotation(World.rot),FlightPosition(World.pos),FVector(World.scale)));
        if(Crushing||Group.Crushed||(!Piece.flex.empty()&&
           std::abs((Piece.suspension()?Group.GearAt:Group.FlexAt)-Piece.track(Motion))>.000001)){
            std::vector<air::Vertex> V;
            Piece.deform(V,Piece.track(Motion));
            if(Crushing)DamagedAirframe->crush(V,Pose);
            FMeshBuffer Scratch;Scratch.Pack(V);
            Component->UpdateMeshSection(0,Scratch.Position,Scratch.Normal,Scratch.Uv,Scratch.Color,Scratch.Tangent);
        }
    }
    Group.Crushed=Crushing;
    Group.FlexAt=Motion.blend;
    Group.GearAt=Motion.gear;
}
void FFlightWorld::CastAircraft(const air::Model* Model,const air::Camera& View,const air::Motion& Motion,
                               air::Unit Kind,double Height){
    if(!Model){
        if(Casting)for(auto& Receiver:Receivers)
            Receiver.second->SetScalarParameterValue(TEXT("AircraftZoom"),0.f);
        Casting=false;return;
    }
    const auto Span=Kind==air::Unit::Jet?27.:Kind==air::Unit::Transport?55.:Kind==air::Unit::Heavy?35.:27.;
    if(NearShadow.update(*Model,View.bodyRot,Motion,Span)){
        constexpr int Size=air::AirShadow::side;
        constexpr int Bytes=Size*Size*4;
        auto* Buffer=static_cast<uint8*>(FMemory::Malloc(Bytes));
        FMemory::Memcpy(Buffer,NearShadow.data().data(),Bytes);
        ShadowTexture->UpdateTextureRegions(0,1,new FUpdateTextureRegion2D(0,0,0,0,Size,Size),Size*4,4,Buffer,
           [](uint8* Source,const FUpdateTextureRegion2D* Region){FMemory::Free(Source);delete Region;});
    }
    const auto P=air::AirShadow::footprint(View.bodyPos);
    auto SetAnchor=[&](UMaterialInstanceDynamic* Material,double Zoom) {
        Material->SetVectorParameterValue(TEXT("AircraftAnchor"),FLinearColor(float(P.x),float(P.y),float(P.z),1.f));
        Material->SetScalarParameterValue(TEXT("AircraftZoom"),float(Zoom));
    };
    for(auto& Receiver:Receivers)SetAnchor(Receiver.second,Height>195.?0.:1./Span);
    for(auto& Receiver:Paint)if(Receiver.first!="Panel")SetAnchor(Receiver.second,1./Span);
    Casting=true;
}
void FFlightWorld::Draw(air::RangeSession& Game,const air::Camera& Eye,double Fraction,bool Showcase,bool Inspect,bool Probe){
    ++Serial;
    DamagedAirframe=Game.showingCrash()?&Game:nullptr;
    SetTerrain(Game.terrain,Game.opt.quality);
    const auto Player=Game.craft();
    const auto Motion=Game.animation(Eye,Fraction);
    CastAircraft(Models.airframe(Player),Eye,Motion,Player,Game.agl);
    const air::Effects::Surroundings environment{Game.terrain,Models,Game.traffic.targets,Game.previous};
    Game.fx.build(Eye,Game.ord,Fraction,Game.opt.quality,Game.nozzle(Eye,Models),Game.opt.effects&&!Showcase,Showcase?nullptr:&environment);
    if(!Showcase&&!Inspect&&Game.arcade.race())Game.arcade.guide(Game.fx.solid,Game.fx.additive,Eye.pos,Motion.seconds);
    const auto& LampA=Game.fx.lights[0];const auto& LampB=Game.fx.lights[1];
    const auto Illuminate=[&](UMaterialInstanceDynamic* Value){
        Value->SetVectorParameterValue(TEXT("SparkA"),FLinearColor(float(LampA.pos.x),float(LampA.pos.y),float(LampA.pos.z),1.f));
        Value->SetVectorParameterValue(TEXT("SparkB"),FLinearColor(float(LampB.pos.x),float(LampB.pos.y),float(LampB.pos.z),1.f));
        Value->SetVectorParameterValue(TEXT("Watts"),FLinearColor(float(LampA.energy),Showcase?-1.f:float(LampB.energy),float(Motion.seconds),1.f));
    };
    for(auto& Pair:Receivers)Illuminate(Pair.second);
    for(auto& Pair:Paint)if(Pair.first!="Panel")Illuminate(Pair.second);
    Sky->SetWorldLocation(FlightPosition(Eye.pos));
    SeaMI->SetScalarParameterValue(TEXT("SimSeconds"),float(Motion.seconds));
    SkyMI->SetScalarParameterValue(TEXT("SimSeconds"),float(Motion.seconds));
    if(!Showcase&&!Inspect&&MapData.update(Eye,Game.ord.time,Game.opt.mapRadius(),Game.opt.mapNorth,
                                       std::max(Game.terrain.extentX,Game.terrain.extentY),Game.terrain.personal().get())){
        constexpr int Size=air::Chart::side;
        constexpr int Bytes=Size*Size*4;
        auto* Buffer=static_cast<uint8*>(FMemory::Malloc(Bytes));
        FMemory::Memcpy(Buffer,MapData.disc.data(),Bytes);
        Radar->UpdateTextureRegions(0,1,new FUpdateTextureRegion2D(0,0,0,0,Size,Size),Size*4,4,Buffer,
           [](uint8* Source,const FUpdateTextureRegion2D* Region){FMemory::Free(Source);delete Region;});
    }
    if(Eye.pilot){
        if(Game.opt.cockpit&&!Game.drill.aa())ShowModel(-2,Models.airframe(Player,true),
                  {Eye.cabinOrigin(),Eye.bodyRot*Eye.cabinRotation},Motion,true);
    }else{
        const auto* Interior=Models.airframe(Player,true);
        if(Interior&&Player==air::Unit::Jet&&!DamagedAirframe){
            // Reuse the matched 1P / 3P glass pivot. Only the exterior supplies
            // glass, with the first-person gauges staying active underneath.
            const auto PilotPoint=Eye.bodyPos+Eye.bodyRot.rotate({4.8613633,0,.83875435});
            ShowModel(-2,Interior,{PilotPoint,Eye.bodyRot},Motion,true);
        }else if(Interior&&Groups[-2].Source!=Interior){
            ShowModel(-2,Interior,{Eye.bodyPos,Eye.bodyRot},Motion,true);
            Groups[-2].Show(false);
        }
        const auto AimAt=Eye.bodyPos+Eye.bodyRot.rotate(air::Drills::pivot)+Eye.aimDir*1400.;
        ShowModel(-1,Models.airframe(Player),{Eye.bodyPos,Eye.bodyRot},Motion,false,Game.drill.aa()?&AimAt:nullptr);
    }
    if(!Showcase&&!Inspect){
        const auto& Targets=Game.traffic.targets;
        for(size_t N=0;N<Targets.size();++N){
            const auto& T=Targets[N];
            if(T.hp<=0)continue;
            const auto* Model=(Game.drill.rollingAA()||Game.drill.dropCrew())?Models.airframe(air::Unit::AA):Models.actor(T);
            if(!Model)continue;
            const auto& Old=N<Game.previous.size()?Game.previous[N]:T;
            const bool Blend=Old.id==T.id&&Old.hp>0&&(T.pos-Old.pos).length()<12;
            const auto Pos=Blend?air::mix(Old.pos,T.pos,Fraction):T.pos;
            const auto Rot=Blend?air::slerp(Old.rot,T.rot,Fraction):T.rot;
            const auto Offset=Pos-Eye.pos;
            if(air::dot(Offset,Eye.rot.forward())< -28.)continue;
            if(!(Eye.spectator&&N==0)&&Offset.length2()>std::pow(1600.+Game.opt.quality*800.,2.))continue;
            if(Game.drill.suspended())air::drawDelivery(Game.fx.solid,Game.fx.additive,Pos,Rot,T.kind,
                Game.drill.cargoTime,Game.drill.canopy,Game.drill.braking);
            else if(Game.drill.delivery()&&Game.drill.landed&&Game.opt.effects&&T.id==air::Drills::vehicleId)
                air::drawLandingDust(Game.fx.smoke,Game.drill.pad,Eye.pos,Eye.rot,Game.drill.landingAge);
            air::Motion ActorMotion{Motion.seconds,T.kind==air::Unit::Transport?1.:0.,
                Game.arcade.elevation(int(N),Pos,Eye.bodyPos)};
            const auto& rival=Game.traffic.rivalPilot;
            if(rival.thinking&&rival.source==T.id&&rival.body.loaded()){
                ActorMotion.blend=rival.body.blend;
                ActorMotion.pitch=air::clamp(rival.body.pitchRate/1.3,-1.,1.);
                ActorMotion.roll=air::clamp(rival.body.rollRate/2.,-1.,1.);
                ActorMotion.yaw=air::clamp(rival.body.yawRate/.85,-1.,1.);
            }
            if(Game.drill.rollingAA())Game.drill.chassisMotion(ActorMotion,Fraction);
            ShowModel(1+int(N),Model,{Pos,Rot},ActorMotion,false,Game.drill.dropCrew()?&Game.drill.dropAxis:Game.drill.delivery()?nullptr:&Eye.bodyPos);
        }
    }
    if(Game.opt.effects&&!Showcase)
        Game.fx.glints(Eye,Game.ord,Game.warning,Game.traffic.targets,Game.jet.pos,Fraction,Game.opt.quality);
    if(Probe){
        // QA-only world-space circular annulus. It goes through the same world
        // FOV, orientation, depth, and GPU raster path as the other geometry.
        auto& Surf=Game.fx.solid;
        const uint32 Base=uint32(Surf.vertices.size());
        constexpr uint32 N=128;
        for(uint32 I=0;I<N;++I){
            const double Angle=2*air::pi*I/N;
            for(double Radius:{.74,.87}){
                const auto P=Eye.pos+Eye.rot.rotate({12.,-2.35+Radius*std::cos(Angle),1.65+Radius*std::sin(Angle)});
                Surf.vertices.push_back({float(P.x),float(P.y),float(P.z),0,0,1,0,0,0xffff00ffu});
            }
            const uint32 A=Base+2*I,B=Base+2*((I+1)%N);
            Surf.indices.insert(Surf.indices.end(),{A,A+1,B,B,A+1,B+1});
        }
    }
    int Slot=0;
    for(const auto& [Weapon,Pose]:Game.fx.rounds)
        ShowModel(10000+(++Slot),Models.munition(Weapon),Pose,{});
    FMeshBuffer Scratch;
    Scratch.Send(Flame,Game.fx.additive);
    Scratch.Send(Vapor,Game.fx.smoke);
    Scratch.Send(Shell,Game.fx.solid);
    for(auto& Pair:Groups)if(Pair.second.Stamp!=Serial)Pair.second.Show(false);
    DamagedAirframe=nullptr;
}
