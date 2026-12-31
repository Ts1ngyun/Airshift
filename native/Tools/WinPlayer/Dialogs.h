#pragma once
#include "Platform.h"
#include <shobjidl.h>
#include <cwctype>
static fs::path knownFolder(REFKNOWNFOLDERID id){
    PWSTR name=nullptr;dx(SHGetKnownFolderPath(id,KF_FLAG_DEFAULT,nullptr,&name),"读取用户文件夹");
    fs::path p(name);CoTaskMemFree(name);return p;
}
static fs::path modulePath(){
    std::wstring name(32768,L'\0');auto count=GetModuleFileNameW(nullptr,name.data(),DWORD(name.size()));
    check(count&&count<name.size(),"读取程序路径");name.resize(count);return name;
}
static void openFolder(const fs::path& folder){
    check(air_packs::plain(folder,true),"找不到保存的文件夹。");
    check(INT_PTR(ShellExecuteW(mainWindow,L"open",folder.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32,"无法打开文件夹。");
}
static void alertBox(const string& text,HWND owner=mainWindow){
    MessageBoxW(owner,wide(text).c_str(),L"掠空  /  AIRSHIFT",MB_OK|MB_ICONINFORMATION);
}
static INT_PTR CALLBACK renameProc(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        SetWindowLongPtrW(wnd,DWLP_USER,lp);
        auto field=GetDlgItem(wnd,101);SetWindowTextW(field,reinterpret_cast<wstring*>(lp)->c_str());
        SendMessageW(field,EM_SETLIMITTEXT,48,0);SendMessageW(field,EM_SETSEL,0,-1);
        SetFocus(field);return FALSE;
    }
    if(msg==WM_COMMAND&&(LOWORD(wp)==IDOK||LOWORD(wp)==IDCANCEL)){
        if(LOWORD(wp)==IDOK){
            wchar_t value[60]{};GetDlgItemTextW(wnd,101,value,60);
            *reinterpret_cast<wstring*>(GetWindowLongPtrW(wnd,DWLP_USER))=value;
        }
        EndDialog(wnd,LOWORD(wp));return TRUE;
    }
    return FALSE;
}
static std::optional<string> renameDialog(const string& initial){
    auto value=wide(initial);
    if(DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(201),mainWindow,renameProc,LPARAM(&value))==IDOK)
        return narrow(value);
    return {};
}
static std::vector<fs::path> pickFiles(const wchar_t* filter,bool several=false,HWND owner=mainWindow){
    std::vector<wchar_t> file(65536);
    OPENFILENAMEW f{};f.lStructSize=sizeof(f);f.hwndOwner=owner;f.lpstrFilter=filter;
    f.nFilterIndex=1;f.lpstrFile=file.data();f.nMaxFile=DWORD(file.size());
    f.Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|
        (several?OFN_ALLOWMULTISELECT:0);
    if(!GetOpenFileNameW(&f))return {};
    auto* p=file.data();fs::path root=p;p+=wcslen(p)+1;
    if(!several||!*p)return {root};
    std::vector<fs::path> files;
    while(*p){files.push_back(root/p);p+=wcslen(p)+1;}
    check(files.size()<=8,"一次最多导入八个文件。");return files;
}
static std::vector<fs::path> workshopFiles(){
    return pickFiles(L"地图与涂装\0*.zip;*.airmap;*.airpaint\0地图 ZIP\0*.zip\0个人地图\0*.airmap\0个人涂装\0*.airpaint\0",true);
}
static fs::path newFile(const string& suggested,const string& ext,HWND owner=mainWindow){
    std::vector<wchar_t> file(32768);
    auto first=wide(suggested),suffix=wide(ext);
    check(first.size()<file.size(),"文件名过长。");
    std::copy(first.begin(),first.end(),file.begin());
    auto filter=L"Airshift  (*."+suffix+L")";filter.push_back(0);filter+=L"*."+suffix;filter.push_back(0);
    OPENFILENAMEW f{};f.lStructSize=sizeof(f);f.hwndOwner=owner;f.lpstrFilter=filter.c_str();f.lpstrDefExt=suffix.c_str();
    f.lpstrTitle=L"导出作品到新文件";f.lpstrFile=file.data();f.nMaxFile=DWORD(file.size());
    f.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    if(!GetSaveFileNameW(&f))return {};
    fs::path target=file.data();check(!fs::exists(target),"请选择一个新文件名。");
    check(_wcsicmp(target.extension().c_str(),(L"."+suffix).c_str())==0,"请保留文件扩展名。");
    return target;
}
static fs::path outputDirectory(){
    Com<IFileOpenDialog> dialog;dx(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)),"选择目录");
    FILEOPENDIALOGOPTIONS opts{};dialog->GetOptions(&opts);
    dialog->SetOptions(opts|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT);
    dialog->SetTitle(L"生成投稿目录，仅保存到本机");
    if(FAILED(dialog->Show(mainWindow)))return {};
    Com<IShellItem> result;dx(dialog->GetResult(&result),"读取目录");
    PWSTR text=nullptr;dx(result->GetDisplayName(SIGDN_FILESYSPATH,&text),"读取路径");
    fs::path p(text);CoTaskMemFree(text);return p;
}
static string urlComponent(const string& value){
    string result;static constexpr char hex[]="0123456789ABCDEF";
    for(unsigned char c:value){
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'||c=='~')result+=c;
        else{result+='%';result+=hex[c>>4];result+=hex[c&15];}
    }
    return result;
}
