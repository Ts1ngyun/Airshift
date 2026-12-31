// MIT. Small bounded reader/writer for the six-field Airshift Paint archive.
// Do not recursively deserialize property lists, follow class names or trust offsets.
#pragma once
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cmath>
#include <map>
#include <span>
#include <string>
#include <stdexcept>
#include <vector>
namespace air_paint {
using Bytes=std::vector<unsigned char>;
using View=std::span<const unsigned char>;
using std::string;
inline void need(bool yes){if(!yes)throw std::runtime_error("涂装文件结构不完整或不受支持。");}
inline uint64_t integer(View p){
    need(p.size()&&p.size()<=8);uint64_t x=0;
    for(auto e:p)x=(x<<8)|e;return x;
}
struct Reader {
    View bytes;
    size_t refs=0,limit=0,root=0;
    std::vector<size_t> at;
    explicit Reader(View input):bytes(input){
        need(bytes.size()>=44&&bytes.size()<=27u*1024*1024&&
            std::equal(bytes.begin(),bytes.begin()+8,"bplist00"));
        auto t=bytes.last(32);
        const size_t width=t[6],n=integer(t.subspan(8,8));
        refs=t[7];root=integer(t.subspan(16,8));limit=integer(t.last(8));
        need(width&&width<=8&&refs&&refs<=8&&n>0&&n<=256&&root<n&&
            limit>=8&&limit<bytes.size()-32&&width*n==bytes.size()-32-limit);
        for(size_t i=0;i<n;++i){
            size_t off=integer(bytes.subspan(limit+i*width,width));need(off>=8&&off<limit);
            at.push_back(off);
        }
    }
    View take(size_t p,size_t n)const{need(p<limit&&n<=limit-p);return bytes.subspan(p,n);}
    size_t pos(size_t id)const{need(id<at.size());return at[id];}
    View item(size_t id,unsigned type,size_t step=1,size_t max=128)const{
        auto p=pos(id);unsigned head=bytes[p++];
        need((head>>4)==type);
        size_t n=head&15;
        if(n==15){
            unsigned fmt=take(p++,1)[0];need(fmt>=16&&fmt<=19);
            auto k=1u<<(fmt&15);n=integer(take(p,k));p+=k;
        }
        need(n<=max);return take(p,n*step);
    }
    size_t id(View v,size_t k)const{need(k<v.size()/refs);return integer(v.subspan(k*refs,refs));}
    string ascii(size_t i)const{auto x=item(i,5);for(auto ch:x)need(ch>=32&&ch<=126);return {x.begin(),x.end()};}
    bool flag(size_t i)const{auto h=bytes[pos(i)];need(h==8||h==9);return h==9;}
    double number(size_t i)const{
        auto p=pos(i);unsigned h=bytes[p++];
        need((h>=16&&h<=19)||h==34||h==35);
        auto u=integer(take(p,1u<<(h&15)));
        double n=h==34?double(std::bit_cast<float>(uint32_t(u))):h==35?std::bit_cast<double>(u):
              h==19?double(std::bit_cast<int64_t>(u)):double(u);
        need(std::isfinite(n));return n;
    }
    template<class Design> string decode(Design& d,Bytes& image)const{
        auto dict=item(root,13,refs*2,6);need(dict.size()==refs*12);
        std::map<string,size_t> fields;
        for(size_t i=0;i<6;++i)need(fields.emplace(ascii(id(dict,i)),id(dict,i+6)).second);
        need(fields.contains("format")&&fields.contains("version")&&fields.contains("body")&&
             fields.contains("linked")&&fields.contains("image")&&fields.contains("faces"));
        need(ascii(fields.at("format"))=="Airshift Paint"&&number(fields.at("version"))==1);
        d.link=flag(fields.at("linked"));
        auto faces=item(fields.at("faces"),10,refs,6);need(faces.size()==refs*6);
        for(size_t f=0;f<6;++f){
            auto a=item(id(faces,f),10,refs,8);need(a.size()==refs*8);
            auto& l=d.layer[f];
            l={number(id(a,0)),number(id(a,1)),number(id(a,2)),number(id(a,3)),number(id(a,4)),
               flag(id(a,5)),flag(id(a,6)),flag(id(a,7))};
            need(l.valid());
        }
        auto png=item(fields.at("image"),4,1,27u*1024*1024);
        image.assign(png.begin(),png.end());return ascii(fields.at("body"));
    }
};
struct Writer {
    Bytes out{'b','p','l','i','s','t','0','0'};
    std::vector<size_t> offsets;
    void integer(uint64_t x,int width){for(int i=width-1;i>=0;i--)out.push_back(uint8_t(x>>(8*i)));}
    unsigned char object(unsigned token){
        need(offsets.size()<255);offsets.push_back(out.size());out.push_back(uint8_t(token));return uint8_t(offsets.size()-1);
    }
    unsigned char sequence(unsigned token,size_t n){
        auto slot=object(token|unsigned(std::min<size_t>(15,n)));
        if(n>=15){out.push_back(0x12);integer(n,4);}return slot;
    }
    unsigned char ascii(const string& s){
        auto id=sequence(0x50,s.size());out.insert(out.end(),s.begin(),s.end());return id;
    }
    unsigned char number(double n){auto id=object(0x23);integer(std::bit_cast<uint64_t>(n),8);return id;}
    unsigned char array(const Bytes& a){
        auto id=sequence(0xa0,a.size());out.insert(out.end(),a.begin(),a.end());return id;
    }
    template<class Design> Bytes encode(const Design& d,const string& body,View image){
        need(!image.empty()&&image.size()<27*1024*1024-65536);
        Bytes names;for(auto name:{"format","version","body","image","faces","linked"})names.push_back(ascii(name));
        auto label=ascii("Airshift Paint"),version=object(0x10);integer(1,1);
        auto vehicle=ascii(body),pic=sequence(0x40,image.size());out.insert(out.end(),image.begin(),image.end());
        auto yes=object(9),no=object(8);
        Bytes faces;
        for(auto& l:d.layer){
            need(l.valid());faces.push_back(array({number(l.dx),number(l.dy),number(l.size),number(l.angle),number(l.opacity),
                                                    l.uFlip?yes:no,l.vFlip?yes:no,l.active?yes:no}));
        }
        auto layers=array(faces);
        auto root=object(0xd6);out.insert(out.end(),names.begin(),names.end());
        out.insert(out.end(),{label,version,vehicle,pic,layers,d.link?yes:no});
        size_t start=out.size();for(auto p:offsets)integer(p,4);
        integer(0,6);integer(4,1);integer(1,1);integer(offsets.size(),8);integer(root,8);integer(start,8);
        return std::move(out);
    }
};
} // namespace air_paint
