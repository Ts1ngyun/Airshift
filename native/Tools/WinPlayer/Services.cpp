// AIRSHIFT | MIT. Authenticated local resources and HTTPS workshop transport.
#include "Platform.h"
#include "../Workshop/Workshop.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <sodium.h>
extern "C" int32_t air_gcm_open(const unsigned char* key,const unsigned char* input,size_t length,
                               const unsigned char* aad,size_t count,unsigned char* output){
    if(!key||!input||!output||!aad||length<=28||length>(1u<<20)+28||!count||count>1024)return 0;
    BCRYPT_ALG_HANDLE algorithm=nullptr;
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_AES_ALGORITHM,nullptr,0)<0)return 0;
    struct Alg {BCRYPT_ALG_HANDLE a;~Alg(){BCryptCloseAlgorithmProvider(a,0);}} release{algorithm};
    if(BCryptSetProperty(algorithm,BCRYPT_CHAINING_MODE,(PUCHAR)BCRYPT_CHAIN_MODE_GCM,sizeof(BCRYPT_CHAIN_MODE_GCM),0)<0)return 0;
    BCRYPT_KEY_HANDLE session=nullptr;
    if(BCryptGenerateSymmetricKey(algorithm,&session,nullptr,0,const_cast<PUCHAR>(key),32,0)<0)return 0;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce=const_cast<PUCHAR>(input);info.cbNonce=12;
    info.pbAuthData=const_cast<PUCHAR>(aad);info.cbAuthData=ULONG(count);
    info.pbTag=const_cast<PUCHAR>(input+length-16);info.cbTag=16;
    ULONG size=ULONG(length-28),written=0;
    NTSTATUS status=BCryptDecrypt(session,const_cast<PUCHAR>(input+12),size,&info,nullptr,0,output,size,&written,0);
    BCryptDestroyKey(session);
    if(status<0||written!=size){SecureZeroMemory(output,size);return 0;}
    return 1;
}
extern "C" int32_t air_ed25519_verify(const unsigned char* key,const unsigned char* input,size_t length,
                                     const unsigned char* signature){
    static const bool ok=sodium_init()>=0;
    return ok&&key&&input&&signature&&length&&length<=2u*1024*1024&&
           crypto_sign_verify_detached(signature,input,length,key)==0;
}

namespace air_workshop {
bool permitted(const string& address,bool redirect){
    if(address.empty()||address.size()>8192||address.find_first_of("#\\ ")!=string::npos)return false;
    for(unsigned char c:address)if(c<33||c>126)return false;
    if(address==source)return true;
    if(redirect&&(address.starts_with("https://release-assets.githubusercontent.com/")||
                  address.starts_with("https://objects.githubusercontent.com/")))return true;
    if(!address.starts_with(origin))return false;
    auto path=address.substr(strlen(origin));
    auto slash=path.find('/');
    return slash!=string::npos&&path.find('/',slash+1)==string::npos&&path.find("..")==string::npos&&
         (path.starts_with("workshop-")||path.starts_with("community-"))&&
         path.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./")==string::npos&&
         (path.ends_with(".zip")||path.ends_with(".airmap")||path.ends_with(".airpaint"));
}
struct HttpHandle {
    HINTERNET h;
    explicit HttpHandle(HINTERNET p):h(p){require(h,"无法连接 GitHub。请检查网络。");}
    HttpHandle(const HttpHandle&)=delete;
    ~HttpHandle(){WinHttpCloseHandle(h);}
    operator HINTERNET()const{return h;}
};
void downloadCancellable(const string& address,const fs::path& path,uint64_t limit,const Progress& tick,
                         const std::atomic_bool* cancel){
    require(permitted(address)&&limit&&limit<=1024*M,"工坊下载地址或大小不符合要求。");
    auto abort=[&]{require(!cancel||!cancel->load(),"已取消。");};
    auto start=secondsNow();
    HttpHandle session(WinHttpOpen(L"Airshift/0.2.16",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                         WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
    WinHttpSetTimeouts(session,10000,15000,25000,25000);
    string url=address;
    for(unsigned hop=0;hop<=4;++hop){
        abort();require(permitted(url,hop>0),"已阻止非 GitHub 地址。");
        size_t first=url.find('/',8);
        auto host=wide(url.substr(8,first-8)),resource=wide(url.substr(first));
        HttpHandle conn(WinHttpConnect(session,host.c_str(),INTERNET_DEFAULT_HTTPS_PORT,0));
        HttpHandle request(WinHttpOpenRequest(conn,L"GET",resource.c_str(),nullptr,WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_ESCAPE_DISABLE|WINHTTP_FLAG_REFRESH));
        DWORD disable=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION;
        require(WinHttpSetOption(request,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable)),"下载保护不可用。");
        require(WinHttpSendRequest(request,L"Accept-Encoding: identity\r\n",DWORD(-1),nullptr,0,0,0)&&
            WinHttpReceiveResponse(request,nullptr),"GitHub 请求失败。");
        DWORD code=0,n=sizeof(code);
        require(WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&n,nullptr),
                "获取下载状态失败。");
        if(code==301||code==302||code==303||code==307||code==308){
            wchar_t loc[8193]{};n=sizeof(loc);
            require(WinHttpQueryHeaders(request,WINHTTP_QUERY_LOCATION,nullptr,loc,&n,nullptr),"下载重定向无效。");
            url=narrow(loc);continue;
        }
        require(code==200,"GitHub 暂时无法提供此文件。");
        DWORD expected=0;n=sizeof(expected);
        if(WinHttpQueryHeaders(request,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&expected,&n,nullptr))
            require(expected&&expected<=limit,"工坊下载文件过大。");
        HANDLE sink=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        require(sink!=INVALID_HANDLE_VALUE,"无法新建下载文件。");
        struct File {HANDLE h;~File(){CloseHandle(h);}} close{sink};
        std::array<BYTE,65536> chunk;uint64_t size=0;int last=-1;
        for(;;){
            abort();require(secondsNow()-start<(limit<=2*M?45.:1800.),"工坊下载超时。");
            DWORD got=0,wrote=0;
            require(WinHttpReadData(request,chunk.data(),DWORD(chunk.size()),&got),"下载中断。");
            if(!got)break;
            require(got<=limit-size&&WriteFile(sink,chunk.data(),got,&wrote,nullptr)&&wrote==got,
                    "下载超出限定大小，或磁盘空间不足。");
            size+=got;int pc=int(size*100/limit);
            if(pc!=last&&tick){last=pc;tick(pc,"从 GitHub 下载");}
        }
        require(size&&(!expected||size==expected),"下载不完整。");return;
    }
    throw std::runtime_error("GitHub 重定向次数过多。");
}
void download(const string& address,const fs::path& output,uint64_t max,const Progress& progress){
    downloadCancellable(address,output,max,progress,nullptr);
}
}
