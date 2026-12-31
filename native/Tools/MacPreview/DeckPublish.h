// Airshift | MIT. The signed catalogue remains read-only for players. A
// volunteer submission is a separate release on the author's own repository.
// The web view can request the current bundle, never a path or CLI arguments.
#pragma once
#include "DeckState.h"
namespace air_deck::publishing {
using namespace air_workshop;
using Args=std::vector<string>;
using Run=std::function<string(const Args&,const char*)>;
struct Bundle {
    fs::path folder;
    Json entry;
    string repo,manifestHash;
    uint64_t draft=0;
    bool live=false;
    bool valid()const{return !folder.empty()&&!entry.is_null();}
    string link()const{return live?"https://github.com/"+repo+"/releases/tag/"+field(entry,"tag"):"";}
};
inline fs::path tool(){
    std::error_code ec;
    auto user=fs::path(NSHomeDirectory().fileSystemRepresentation);
    for(auto candidate:{fs::path("/opt/homebrew/bin/gh"),fs::path("/usr/local/bin/gh"),user/".local/bin/gh"}){
        auto file=fs::canonical(candidate,ec);
        if(!ec&&file.filename()=="gh"&&plain(file)&&!::access(file.c_str(),X_OK))return file;
    }
    return {};
}
inline string repository(const string& user,const string& name){
    require(githubName(user)&&!name.empty()&&name.size()<=81&&
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")==name.npos&&
        std::isalnum((unsigned char)name[0])&&name.find("..")==name.npos&&name.back()!='.',
        "请填写你的作品仓库名称，不要填网址、账号或斜线。");
    const string repo=user+"/"+name;
    require(strcasecmp(repo.c_str(),"Ts1ngyun/Airshift")!=0,"请用自己的作品仓库，不能直接上传到游戏主仓库。");
    return repo;
}
inline void checkBundle(const Bundle& b,const fs::path& location){
    require(b.valid()&&plain(location,true),"请重新生成投稿文件。");
    auto item=air_workshop::Entry::read(b.entry);
    require(!item.slot()&&item.tag=="community-"+item.id+"-"+item.release,"投稿文件编号无效。");
    auto path=location/item.file;
    auto manifest=air_seal::readFile(location/"submission.json",16384);
    require(air_seal::sha(manifest)==b.manifestHash&&air_seal::parse(manifest)==b.entry&&
        plain(path)&&fs::file_size(path)==item.bytes&&fingerprint(path)==item.hash,
        "投稿文件已更改，未继续上传。请重新生成。");
}
inline void checkAccount(const Run& gh,const string& user,const string& repo){
    auto name=gh({"api","user","--jq",".login"},"请安装 GitHub CLI 并用投稿账号登录 github.com。");
    require(name==user,"GitHub 当前登录账号与投稿人不一致，请核对大小写。");
    auto response=air_seal::parse(gh({"api","repos/"+repo,"--jq",
        "{name:.full_name,public:(.visibility == \"public\"),push:.permissions.push,archived:.archived}"},
        "请先在 GitHub 创建并初始化你的公开作品仓库。"));
    require(response.value("name","")==repo&&yes(response,"public")&&yes(response,"push")&&!response.value("archived",true),
        "请使用本人有写入权限且未归档的公开仓库，名称需要完全一致。");
}
inline void verifyRemote(const Bundle& b,const Json& entry,bool draft){
    const auto& item=b.entry;
    require(entry.at("id")==b.draft&&entry.at("draft")==draft&&entry.at("tag_name")==item.at("tag")&&
            entry.at("author").at("login")==item.at("author")&&entry.at("assets").is_array()&&
            entry.at("assets").size()==2,"远端版本、作者或文件数量不一致，请在 GitHub 复查。");
    std::map<string,string> expected{{field(item,"file"),field(item,"sha256")},{"submission.json",b.manifestHash}};
    for(const auto& file:entry.at("assets")){
        auto it=expected.find(field(file,"name"));
        require(it!=expected.end()&&file.at("state")=="uploaded"&&file.at("digest")=="sha256:"+it->second,
                "GitHub 未返回一致的文件摘要，请在 GitHub 检查草稿。");
        expected.erase(it);
    }
    require(expected.empty(),"上传清单不完整。");
}
// Read the draft by numeric release ID, never publish by a mutable tag.
inline void run(Bundle& b,const fs::path& stage,const Json& form,bool publish,const Run& gh,const Progress& tick){
    require(b.valid()&&!b.live,"请先准备一份新的投稿。");
    const auto item=air_workshop::Entry::read(b.entry);
    const auto repo=repository(item.author,field(form,"repository",81));
    require(yes(form,"network")&&yes(form,"rights")&&yes(form,"confirmed")&&field(form,"hash",64)==item.hash,
        "请核对作者、目标仓库和文件并确认本次操作。");
    require(publish?b.draft&&b.repo==repo&&yes(form,"allowPublic"):!b.draft,"需要先上传并核验对应仓库的草稿。");
    report(tick,5,"核验本机作品");
    checkBundle(b,b.folder);
    report(tick,18,"核对 GitHub 登录账号及仓库权限");
    checkAccount(gh,item.author,repo);
    const auto endpoint="repos/"+repo+"/releases/";
    if(!publish){
        // Only two validated files leave the machine. The owner's working
        // folder can be changed independently of this immutable snapshot.
        copyNew(b.folder/item.file,stage/item.file);
        copyNew(b.folder/"submission.json",stage/"submission.json");
        checkBundle(b,stage);
        report(tick,32,"正在上传两个文件到草稿");
        gh({"release","create",item.tag,(stage/item.file).string(),(stage/"submission.json").string(),
            "--repo=github.com/"+repo,"--draft","--title="+item.title+" "+item.release,
            "--notes="+string(shareNotice)+"\n\n"+notice+"\n\n"+item.license+" · "+item.hash},
            "上传没有完成。请检查仓库是否已初始化、标签是否重复，以及 GitHub 上是否留有草稿。");
        b.repo=repo;
        const auto response=air_seal::parse(gh({"release","view",item.tag,"--repo=github.com/"+repo,
            "--json","databaseId,isDraft"},"无法读取刚刚建立的草稿，请查看 GitHub Releases。"));
        require(yes(response,"isDraft"),"未识别到草稿，请在 GitHub 复查。");
        b.draft=air_workshop::count(response,"databaseId",UINT64_MAX);
    }
    report(tick,78,"从 GitHub 回读草稿和两份文件摘要");
    const auto resource=endpoint+std::to_string(b.draft);
    verifyRemote(b,air_seal::parse(gh({"api",resource},"无法读取草稿，请在 GitHub 检查。")),true);
    if(!publish)return;
    checkBundle(b,b.folder);
    report(tick,88,"正在公开你确认的这个版本");
    auto result=air_seal::parse(gh({"api","--method","PATCH",resource,"-F","draft=false","-f","make_latest=false"},
        "GitHub 未确认发布结果。请先查看仓库，再决定是否重试。"));
    verifyRemote(b,result,false);b.live=true;
}

#ifdef AIRSHIFT_DECK_QA
// Test-only session. The executable has no implementation for invoking gh.
inline Run testCli(const Bundle& b,const Json& a){
    return [b,a](const Args& argv,const char*)->string{
        const auto item=air_workshop::Entry::read(b.entry);
        require(item.author=="DeckTester"&&field(a,"repository")=="mock-works","No network in publish test");
        const auto test=a.value("simulate","");
        const auto user=test=="wrongUser"?"Other":item.author;
        if(argv[0]=="api"&&argv[1]=="user")return user;
        if(argv[0]=="api"&&argv[1]=="repos/DeckTester/mock-works")
            return Json{{"name","DeckTester/mock-works"},{"public",test!="private"},{"push",true},{"archived",false}}.dump();
        if(argv[0]=="release"&&argv[1]=="create"){
            require(argv.size()==9&&argv[2]==item.tag&&fs::path(argv[3]).filename()==item.file&&
                fs::path(argv[4]).filename()=="submission.json"&&argv[5]=="--repo=github.com/DeckTester/mock-works"&&
                argv[6]=="--draft","Unexpected release arguments");
            checkBundle(b,fs::path(argv[3]).parent_path());return "";
        }
        if(argv[0]=="release"&&argv[1]=="view")return R"({"databaseId":77,"isDraft":true})";
        const bool draft=argv[1]!="--method";
        if(!draft)require(argv[2]=="PATCH"&&argv[5]=="draft=false"&&argv[7]=="make_latest=false","Unsafe publication flags");
        require(argv[draft?1:3]=="repos/DeckTester/mock-works/releases/77","unexpected endpoint");
        Json files=Json::array({{{"name",item.file},{"state","uploaded"},{"digest","sha256:"+(test=="badHash"?string(64,'0'):item.hash)}},
                                 {{"name","submission.json"},{"state","uploaded"},{"digest","sha256:"+b.manifestHash}}});
        if(test=="extra")files.push_back(files.front());
        return Json{{"id",77},{"draft",draft},{"author",{{"login",user}}},{"tag_name",item.tag},{"assets",files}}.dump();
    };
}
#else
// Direct argv execution. No shell, no browser-supplied URL or credential.
// gh uses its existing github.com login. No stdout/stderr is shown to the page.
inline Run cli(fs::path scratch){
    auto binary=tool();
    require(!binary.empty(),"没有找到 GitHub CLI。仍可用本地投稿文件在 GitHub 手动发布。");
    return [scratch,binary](const Args& args,const char* reason)->string {
        @autoreleasepool{
            auto name=scratch/("reply-"+air_packs::nonce());
            auto path=NS(name.string());
            require([NSFileManager.defaultManager createFileAtPath:path contents:nil attributes:nil],"不能创建临时响应文件。");
            auto out=[NSFileHandle fileHandleForWritingAtPath:path];
            require(out,"无法读取 GitHub 的响应。");
            auto* process=[NSTask new];
            process.executableURL=[NSURL fileURLWithPath:NS(binary.string())];
            auto argv=[NSMutableArray new];
            for(const auto& arg:args)[argv addObject:NS(arg)];
            process.arguments=argv;
            process.currentDirectoryURL=[NSURL fileURLWithPath:NS(scratch.string()) isDirectory:YES];
            process.environment=@{@"HOME":NSHomeDirectory(),@"PATH":@"/usr/bin:/bin:/usr/sbin:/sbin:/opt/homebrew/bin:/usr/local/bin",
                @"LANG":@"en_US.UTF-8",@"GH_HOST":@"github.com",@"GH_PROMPT_DISABLED":@"1",@"GH_NO_UPDATE_NOTIFIER":@"1",
                @"GH_NO_EXTENSION_UPDATE_NOTIFIER":@"1",@"GH_PAGER":@"cat",@"GH_PROGRESS_DISABLED":@"1",@"NO_COLOR":@"1"};
            process.standardInput=NSFileHandle.fileHandleWithNullDevice;
            process.standardOutput=out;
            process.standardError=NSFileHandle.fileHandleWithNullDevice;
            auto done=dispatch_semaphore_create(0);
            process.terminationHandler=^(NSTask* t){dispatch_semaphore_signal(done);};
            NSError* error=nil;
            require([process launchAndReturnError:&error],"GitHub CLI 无法启动，请检查本机安装。");
            const int timeout=args.front()=="release"&&args.at(1)=="create"?1800:65;
            if(dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,int64_t(timeout)*NSEC_PER_SEC))){
                if(process.running)[process terminate];
                throw std::runtime_error("GitHub 响应超时，请先核实仓库中的状态。");
            }
            [out closeFile];
            require(process.terminationStatus==0,reason);
            string result;
            if(fs::file_size(name))result=air_seal::readFile(name,2*M);
            while(!result.empty()&&(result.back()=='\n'||result.back()=='\r'))result.pop_back();
            return result;
        }
    };
}
#endif
} // namespace air_deck::publishing
