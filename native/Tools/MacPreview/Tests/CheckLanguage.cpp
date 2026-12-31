// Standalone C++20 test. Does not require extracted game data or release keys.
#include "../DeckLanguage.h"
#include <iostream>
#include <stdexcept>
using namespace air_copy;
void expect(bool pass,const string& detail){
    if(!pass)throw std::runtime_error(detail);
}
int main(int argc,char** argv){
    if(argc!=2){std::cerr<<"Expected the installed zh-cat.json path\n";return 2;}
    try{
        Book b;
        expect(b.load(argv[1]),"language table");
        const auto& messages=b.source.at("messages");
        expect(messages.size()==b.lines.size()&&messages.size()>=943,"lost copy");
        for(auto& [plain,cat]:b.lines){
            expect(!plain.empty()&&!cat.empty()&&plain!=cat,"empty or duplicate");
            expect(b.render(plain)==plain,"default modified: "+plain);
        }
        b.selected=true;
        for(auto& [plain,cat]:b.lines)expect(b.render(plain)==cat,"lookup "+plain);
        for(auto& [_,keys]:b.parts)for(auto& part:keys)
            expect(b.render("[Mouse 5] "+part+" 167 m")=="[Mouse 5] "+b.lines.at(part)+" 167 m","compound "+part);
        for(auto* fixed:{"镭射锁定","导弹锁定中","导弹锁定","导弹来袭","简体中文","极其猫中文","应用并返回","F-45A","0.5 s","AA 级景区"})
            expect(b.render(fixed)==fixed,"protected label");
        expect(b.render("超出外沿 14.6 m，罚时 4 秒，连穿中断。")=="偏出环外 14.6 m，罚 4 秒，连穿断了。","gate penalty");
        expect(b.render("距离穿心区还差 0.5 m。")=="离穿心还差 0.5 m。","gate centre");
        expect(b.render("与 F-45A 相撞，耐久耗尽。")=="和 F-45A 撞上了，下把再来。","flight record");
        expect(b.render("[右 Shift] 建立空速，注意热量。")=="[右 Shift] 拉起空速，留意热量。","live binding");
        const auto count=b.lines.size();
        expect(!b.load("")&&!b.active()&&b.render("制动")=="制动","fallback");
        std::cout<<"PASS "<<count<<" pairs in both directions, fragments, controls, warnings and numbers\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
