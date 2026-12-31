#include "Transport.h"
#import <Foundation/Foundation.h>
#include <atomic>
#include <cstdio>
namespace air_workshop {
bool permitted(const string& address,bool redirect){
    if(address.empty()||address.size()>8192||address.find_first_of("\r\n\t\\ ")!=string::npos)return false;
    NSURL* u=[NSURL URLWithString:[NSString stringWithUTF8String:address.c_str()]];
    if(!u||![u.scheme isEqualToString:@"https"]||u.user||u.password||u.port||u.fragment)return false;
    if(address==source)return true;
    if(redirect&&([u.host isEqualToString:@"release-assets.githubusercontent.com"]||
                  [u.host isEqualToString:@"objects.githubusercontent.com"]))return true;
    if(!address.starts_with(origin)||u.query)return false;
    const auto part=address.substr(std::char_traits<char>::length(origin));
    const auto slash=part.find('/');
    return slash!=string::npos&&part.find('/',slash+1)==string::npos&&part.find("..")==string::npos&&
        (part.starts_with("workshop-")||part.starts_with("community-"))&&
        part.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./")==string::npos&&
        (part.ends_with(".zip")||part.ends_with(".airmap")||part.ends_with(".airpaint"));
}
}
@interface ASReleaseDownload : NSObject<NSURLSessionDataDelegate>{
@public
    FILE* sink;
    uint64_t cap,written;
    int status,hops,percent;
    bool success,cancelled;
    dispatch_semaphore_t done;
    air_packs::Progress report;
}
@end
@implementation ASReleaseDownload
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task
 willPerformHTTPRedirection:(NSHTTPURLResponse*)response newRequest:(NSURLRequest*)request
 completionHandler:(void (^)(NSURLRequest*))reply{
    const auto p=request.URL.absoluteString.UTF8String;
    bool ok=p&&++hops<=4&&air_workshop::permitted(p,true);
    if(!ok)cancelled=true;
    reply(ok?request:nil);
}
- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task
 didReceiveResponse:(NSURLResponse*)response completionHandler:(void (^)(NSURLSessionResponseDisposition))reply{
    if([response isKindOfClass:NSHTTPURLResponse.class])status=int([(NSHTTPURLResponse*)response statusCode]);
    const bool ok=status==200&&response.expectedContentLength<=int64_t(cap)&&!cancelled;
    if(!ok)cancelled=true;
    reply(ok?NSURLSessionResponseAllow:NSURLSessionResponseCancel);
}
- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveData:(NSData*)data{
    if(cancelled||data.length>cap-written||std::fwrite(data.bytes,1,data.length,sink)!=data.length){
        cancelled=true;[task cancel];return;
    }
    written+=data.length;
    const int pc=int(100*written/cap);
    if(pc!=percent&&report){
        percent=pc;
        try{report(pc,"从 GitHub 下载");}catch(...){cancelled=true;[task cancel];}
    }
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error{
    success=!error&&!cancelled&&status==200&&written>0;
    dispatch_semaphore_signal(done);
}
@end
namespace air_workshop {
void download(const string& address,const fs::path& output,uint64_t limit,const Progress& cb){
    downloadCancellable(address,output,limit,cb,nullptr);
}
void downloadCancellable(const string& address,const fs::path& output,uint64_t limit,const Progress& cb,const std::atomic_bool* stop){
    require(permitted(address)&&limit&&limit<=1000*M,"只允许读取 Airshift 的公开 GitHub 工坊。");
    @autoreleasepool {
        auto* worker=[ASReleaseDownload new];
        worker->cap=limit;worker->report=cb;worker->percent=-1;
        worker->done=dispatch_semaphore_create(0);
        worker->sink=std::fopen(output.c_str(),"wbx");
        require(worker->sink,"无法创建工坊下载文件。");
        NSURLSessionConfiguration* c=[NSURLSessionConfiguration ephemeralSessionConfiguration];
        c.URLCache=nil;c.HTTPCookieStorage=nil;c.URLCredentialStorage=nil;c.HTTPShouldSetCookies=NO;
        c.requestCachePolicy=NSURLRequestReloadIgnoringLocalCacheData;
        c.timeoutIntervalForRequest=25.;c.timeoutIntervalForResource=limit<=2*M?35.:1800.;
        c.HTTPAdditionalHeaders=@{@"User-Agent":@"Airshift/0.2.16",@"Accept-Encoding":@"identity"};
        auto* queue=[NSOperationQueue new];queue.maxConcurrentOperationCount=1;
        auto* sess=[NSURLSession sessionWithConfiguration:c delegate:worker delegateQueue:queue];
        auto* task=[sess dataTaskWithURL:[NSURL URLWithString:[NSString stringWithUTF8String:address.c_str()]]];
        [task resume];
        // Called on a workshop worker, never from the simulation/render loop.
        if(!stop)dispatch_semaphore_wait(worker->done,DISPATCH_TIME_FOREVER);
        else while(dispatch_semaphore_wait(worker->done,dispatch_time(DISPATCH_TIME_NOW,120*NSEC_PER_MSEC))){
            if(!stop->load())continue;
            [task cancel];
            // Keep the stream alive until the serial delegate has stopped.
            dispatch_semaphore_wait(worker->done,DISPATCH_TIME_FOREVER);
            break;
        }
        [sess finishTasksAndInvalidate];
        const bool complete=std::fclose(worker->sink)==0&&worker->success;
        if(!complete||(stop&&stop->load())){
            std::error_code ec;fs::remove(output,ec);
            if(stop&&stop->load())throw std::runtime_error("已取消，保留原有内容。");
            throw std::runtime_error("GitHub 下载失败，已保留原有内容。");
        }
    }
}
}
