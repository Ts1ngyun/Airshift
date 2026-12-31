// Vector mark shared by both desktop application icons.
#import <AppKit/AppKit.h>
#include <string>
#include <cmath>
#include <cstdlib>
int main(int argc,const char** argv){
    if(argc!=2)return 2;
    @autoreleasepool {
        auto* dir=[NSString stringWithUTF8String:argv[1]];
        auto color=[](unsigned int rgb,double a=1.){return [NSColor colorWithSRGBRed:((rgb>>16)&255)/255. green:((rgb>>8)&255)/255. blue:(rgb&255)/255. alpha:a];};
        for(int n:{16,32,128,256,512})for(int scale:{1,2})@autoreleasepool{
            int size=n*scale;
            auto* out=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:size pixelsHigh:size bitsPerSample:8
                samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:size*4 bitsPerPixel:32];
            [NSGraphicsContext saveGraphicsState];
            auto* g=[NSGraphicsContext graphicsContextWithBitmapImageRep:out];
            [NSGraphicsContext setCurrentContext:g];
            CGContextScaleCTM(g.CGContext,size/1024.,size/1024.);
            auto* plate=[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(55,55,914,914) xRadius:208 yRadius:208];
            auto* gradient=[[NSGradient alloc] initWithStartingColor:color(0x081318) endingColor:color(0x203f45)];
            [gradient drawInBezierPath:plate angle:82.];
            [color(0xb2eae3,.48) setStroke];plate.lineWidth=6;[plate stroke];
            auto* trace=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(167,167,690,690)];
            [color(0x7bdfd2,.32) setStroke];trace.lineWidth=5;[trace stroke];
            for(int d=0;d<32;++d){
                const double u=d*2.*M_PI/32.;
                auto* line=[NSBezierPath bezierPath];
                const double len=d%8?12:32;
                [line moveToPoint:NSMakePoint(512+cos(u)*345,512+sin(u)*345)];
                [line lineToPoint:NSMakePoint(512+cos(u)*(345+len),512+sin(u)*(345+len))];
                line.lineWidth=d%8?4:10;[line stroke];
            }
            auto* wing=[NSBezierPath bezierPath];
            [wing moveToPoint:NSMakePoint(512,836)];
            [wing curveToPoint:NSMakePoint(548,653) controlPoint1:NSMakePoint(536,800) controlPoint2:NSMakePoint(543,741)];
            for(auto p: {NSMakePoint(819,399),NSMakePoint(819,337),NSMakePoint(567,433),NSMakePoint(555,322),
                         NSMakePoint(650,235),NSMakePoint(650,205),NSMakePoint(512,247),
                         NSMakePoint(374,205),NSMakePoint(374,235),NSMakePoint(469,322),NSMakePoint(457,433),
                         NSMakePoint(205,337),NSMakePoint(205,399),NSMakePoint(476,653)})[wing lineToPoint:p];
            [wing curveToPoint:NSMakePoint(512,836) controlPoint1:NSMakePoint(481,741) controlPoint2:NSMakePoint(488,800)];
            [wing closePath];
            auto* green=[[NSGradient alloc] initWithStartingColor:color(0x26c493) endingColor:color(0x9affa4)];
            [green drawInBezierPath:wing angle:82.];
            [color(0x123733) setFill];[[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(497,565,30,115)] fill];
            [NSGraphicsContext restoreGraphicsState];
            NSString* file=[NSString stringWithFormat:@"icon_%dx%d%@.png",n,n,scale==1?@"":@"@2x"];
            auto* data=[out representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
            if(![data writeToFile:[dir stringByAppendingPathComponent:file] atomically:YES])return 3;
        }
    }
}
