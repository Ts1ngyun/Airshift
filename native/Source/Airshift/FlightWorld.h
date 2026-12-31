#pragma once
#include "CoreMinimal.h"
#include "Sim/RangeSession.h"
#include "Sim/AirShadow.h"
#include "Sim/Chart.h"
#include <map>
#include <vector>

class AAirshiftPawn;
class UTexture2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

inline FVector FlightPosition(air::Vec3 p){return {100*p.x,100*p.y,100*p.z};}
inline FQuat FlightRotation(air::Quat q){return {q.x,q.y,q.z,q.w};}
inline FString FlightString(const std::string& s){return FString(UTF8_TO_TCHAR(s.c_str()));}

struct FFlightWorld {
    bool Initialize(AAirshiftPawn* Pawn, air::RangeSession& Game, const FString& Content, FString& Error);
    void Draw(air::RangeSession& Game,const air::Camera& Eye,double Fraction,bool Showcase=false,bool Inspect=false,bool Probe=false);
    void SetTerrain(const air::Terrain& Terrain,int Quality);
    air::FlightModels Models;
    std::array<UTexture2D*,21> Artwork{};
    UTexture2D* Deck(int N)const{return N>=0&&N<21?Artwork[N]:nullptr;}
    UTexture2D* Chart=nullptr;
    UTexture2D* Radar=nullptr;
    UTexture2D* LossAA=nullptr;
    UTexture2D* LossLock=nullptr;
    air::Chart MapData;
    UTexture2D* DarkGlass=nullptr;
    int NumSections=0;
private:
    struct FGroup {
        std::vector<UProceduralMeshComponent*> Parts;
        const air::Model* Source=nullptr;
        bool Shown=false,Crushed=false;
        double FlexAt=-2,GearAt=-2;
        int Stamp=0;
        void Show(bool Value);
    };
    const air::RangeSession* DamagedAirframe=nullptr;
    AAirshiftPawn* Owner=nullptr;
    std::map<std::string,UMaterialInterface*> Library;
    std::map<std::string,UMaterialInstanceDynamic*> Paint;
    std::map<int,FGroup> Groups;
    UProceduralMeshComponent* Sky=nullptr;
    UProceduralMeshComponent* Vapor=nullptr;
    UProceduralMeshComponent* Flame=nullptr;
    UProceduralMeshComponent* Shell=nullptr;
    std::vector<UProceduralMeshComponent*> Coast;
    UMaterialInstanceDynamic* SeaMI=nullptr;
    UMaterialInstanceDynamic* SkyMI=nullptr;
    std::map<std::string,UMaterialInstanceDynamic*> Receivers;
    UTexture2D* ShadowTexture=nullptr;
    air::AirShadow NearShadow;
    bool Casting=false;
    void CastAircraft(const air::Model* Model,const air::Camera& View,const air::Motion& Motion,
                      air::Unit Kind,double Height);
    int Tier=-1,Serial=0;
    bool BodyCheck=false;
    UMaterialInterface* Material(const std::string& Key);
    UProceduralMeshComponent* Create(const air::Surface& Shape,UMaterialInterface* Brush=nullptr);
    void ShowModel(int Id,const air::Model* Model,air::Transform Root,const air::Motion& Motion,bool Inside=false,
                   const air::Vec3* LookAt=nullptr);
    void Destroy(FGroup& Group);
};
