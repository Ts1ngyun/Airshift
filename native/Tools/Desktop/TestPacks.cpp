#include "MapReader.h"
#include <iostream>
using namespace air_packs;
#ifdef _WIN32
int wmain(int argc,wchar_t** argv){
#else
int main(int argc,char** argv){
#endif
    try{
        require((argc==4||argc==5),"Usage: TestPacks <fixtures> <new home> <map pack folder>");
        fs::path fixtures=argv[1],home=argv[2],packs=argv[3];
        require(fs::create_directories(home),"Test directory must be empty.");
        int count=0;
        for(const auto& item:fs::directory_iterator(fixtures/"fail")){
            if(item.path().extension()!=".zip")continue;
            bool rejected=false;
            try{install(home,item.path(),[](const fs::path& p,int slot){verify(doc::read,p,slot);});}
            catch(const std::exception&){rejected=true;}
            if(!rejected)throw std::runtime_error("accepted invalid zip: "+item.path().filename().string());
            ++count;
        }
        require(count>=10&&(!fs::exists(home/"Maps")||fs::is_empty(home/"Maps")),"stale temporary files");
        std::cout<<"PASS rejection / cleanup "<<count<<std::endl;
        auto test=[&](const fs::path& archive,int expected,int repeat){
            int prev=-1;
            auto b=startImport(home,{archive},doc::read,false,[&](int n,const string&){require(n>=prev&&n<=100,"bad progress");prev=n;});
            if(!b.map)throw std::runtime_error(b.error);
            require(prev==100&&b.active.slot==expected&&b.unmodified==repeat,"wrong map slot / cache");
            remember(home,b.active);
            require(doc::selected(home)==expected,"selection not persisted");
            auto again=doc::choose(home,expected,false);require(again&&again->routes.size()==b.map->routes.size(),"restart mismatch");
            require(again->geometryKey==b.map->geometryKey&&again->name==b.map->name,"edited map lost");
            auto saved=home/"plan.json";saveText(saved,doc::metadata(*again).dump());
            auto plan=doc::overlay(again,saved);require(plan&&plan->routes.size()==again->routes.size(),"plan overlay");
            std::cout<<"PASS slot "<<expected<<" routes "<<again->routes.size()<<" cached "<<repeat<<std::endl;
        };
        test(fixtures/"stored.zip",4,0);test(fixtures/"deflate.zip",4,1);
        const auto draft=home/"MapLab"/"project.airmap";
        fs::copy_file(lastUser(home),draft);auto digest=fingerprint(draft);
        std::array<fs::path,2> entries{};
        for(const auto& item:fs::directory_iterator(packs)){
            if(item.path().extension()!=".zip")continue;
            Archive a(item.path());int n=a.identifyMap();if(n==1||n==2)entries[n-1]=item.path();
        }
        if(argc==5){
            test(argv[4],2,0);
            require(ready(home,2,true)&&directory(home,2)==folderFor(home,previousCampus),"old campus");
        }
        for(int i=0;i<2;++i){
            test(entries[i],i+1,0);
            require(ready(home,i+1,true),"installation checksum mismatch");
        }
        if(argc==5){
            require(directory(home,2)==folderFor(home,catalog[1]),"new campus not preferred");
            require(verifiedAt(folderFor(home,previousCampus),previousCampus,true),"old archive overwritten");
            std::cout<<"PASS previous map and separate HD upgrade"<<std::endl;
        }
        auto invalid=startImport(home,{fixtures/"fail"/"bad3.zip"},doc::read,false);
        require(!invalid.map&&invalid.errors==1&&doc::selected(home)==2,"failed import affected working selection");
        require(fingerprint(draft)==digest,"draft modified");
        require(doc::choose(home,3)&&doc::selected(home)==3&&doc::choose(home,4)&&doc::selected(home)==4,"independent draft");
        require(!doc::choose(home,0)&&!doc::selected(home),"default map");
        std::cout<<"PASS fresh profiles, preset and personal routes, draft and selection isolation"<<std::endl;
        return 0;
    }catch(const std::exception& e){std::cerr<<"ERROR: "<<e.what()<<std::endl;return 1;}
}
