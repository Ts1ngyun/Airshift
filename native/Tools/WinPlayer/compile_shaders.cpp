// Build-time only. No HLSL compiler or shader source is needed in the player.
#define NOMINMAX
#include <windows.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <filesystem>
int main(){
    int failed=0,count=0;
    for(const auto& f:std::filesystem::directory_iterator(".")){
        if(f.path().extension()!=".hlsl")continue;
        auto name=f.path().stem().string();
        auto path=f.path();path.replace_extension(".cso");
        std::ifstream in(f.path(),std::ios::binary);
        const std::string src(std::istreambuf_iterator<char>{in},{});
        ID3DBlob *out=nullptr,*err=nullptr;
        const bool vs=name.ends_with("VS");
        HRESULT hr=D3DCompile(src.data(),src.size(),f.path().filename().string().c_str(),nullptr,nullptr,
                   "main",vs?"vs_5_0":"ps_5_0",D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&out,&err);
        if(FAILED(hr)){
            fprintf(stderr,"%s: %lx %s\n",name.c_str(),(long)hr,err?(const char*)err->GetBufferPointer():"");
            ++failed;
        }else{
            std::ofstream file(path,std::ios::binary);
            file.write((const char*)out->GetBufferPointer(),out->GetBufferSize());
            file.close();
            if(!file.good())++failed;else ++count;
        }
        if(err)err->Release();
        if(out)out->Release();
    }
    printf("%d D3D11 shaders compiled, %d failed\n",count,failed);
    return failed||count<31;
}
