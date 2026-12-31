namespace gl {
constexpr size_t maxRecords=150000;
inline const J& field(const J& j,const string& key){
    static const J absent;
    if(j.is_null())return absent;
    ensure(j.is_object(),"glTF 对象格式错误。");
    auto i=j.find(key);return i==j.end()?absent:*i;
}
inline const J& items(const J& j,const char* key,size_t max,bool optional=false){
    static const auto empty=J::array();
    auto& v=field(j,key);if(optional&&v.is_null())return empty;
    return air_packs::doc::list(v,max);
}
inline size_t idx(const J& j,size_t limit){
    ensure(limit&&j.is_number_integer(),"glTF 索引无效。");
    return size_t(air_packs::doc::number(j,0.,double(limit-1)));
}
inline size_t count(const J& j,const string& key,size_t max,size_t def=0){
    return j.contains(key)?idx(j.at(key),max+1):def;
}
template<size_t N> std::array<double,N> tuple(const J& j,std::array<double,N> def){
    if(j.is_null())return def;
    ensure(j.is_array()&&j.size()==N,"glTF 向量数据不完整。");
    for(size_t i=0;i<N;++i)def[i]=air_packs::doc::number(j.at(i),-1.e12,1.e12);
    return def;
}
inline J header(Bytes data,size_t max){
    ensure(!data.empty()&&data.size()<=max,"模型清单长度无效。");
    size_t tokens=0;
    auto r=J::parse(data.begin(),data.end(),[&](int depth,auto,auto&){
        ensure(depth<48&&++tokens<=4000000,"模型清单过于复杂。");return true;
    });
    ensure(r.is_object(),"模型清单格式不正确。");return r;
}
