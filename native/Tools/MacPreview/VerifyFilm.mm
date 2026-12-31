#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
static void must(bool b,const char* why){if(!b){fprintf(stderr,"%s\n",why);exit(2);}}
int main(int argc,char**argv){
 @autoreleasepool{
   must(argc==3,"use VerifyFilm film.mp4 expected_frames");
   const long expected=strtol(argv[2],nullptr,10);must(expected>0,"invalid frame count");
   NSURL* url=[NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
   AVURLAsset* asset=[AVURLAsset URLAssetWithURL:url options:@{AVURLAssetPreferPreciseDurationAndTimingKey:@YES}];
   NSArray<AVAssetTrack*>* video=[asset tracksWithMediaType:AVMediaTypeVideo],*sound=[asset tracksWithMediaType:AVMediaTypeAudio];
   must(video.count==1&&sound.count==1,"missing tracks");
   printf("duration %.6f s, %d x %d @ %.3f, one audio track\n",CMTimeGetSeconds(asset.duration),(int)video[0].naturalSize.width,(int)video[0].naturalSize.height,video[0].nominalFrameRate);
   must(video[0].naturalSize.width==1600&&video[0].naturalSize.height==900&&std::abs(video[0].nominalFrameRate-60.)<.01,"unexpected frame dimensions/timing");
   const AudioStreamBasicDescription* desc=CMAudioFormatDescriptionGetStreamBasicDescription((__bridge CMAudioFormatDescriptionRef)sound[0].formatDescriptions[0]);
   printf("audio %d channels at %.0f Hz\n",desc->mChannelsPerFrame,desc->mSampleRate);
   must(desc->mChannelsPerFrame==2&&desc->mSampleRate==48000,"audio format");
   for(int i=0;i<2;i++){
     NSError* error=nil;
     AVAssetReader* reader=[AVAssetReader assetReaderWithAsset:asset error:&error];
     must(reader!=nil,"reader");
     AVAssetReaderTrackOutput* out=[AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:(i?sound[0]:video[0]) outputSettings:i?@{AVFormatIDKey:@(kAudioFormatLinearPCM),AVLinearPCMBitDepthKey:@16,AVLinearPCMIsFloatKey:@NO,AVLinearPCMIsNonInterleaved:@NO}:@{(NSString*)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange)}];
     out.alwaysCopiesSampleData=NO;
     [reader addOutput:out];must([reader startReading],"start");
     long samples=0; double last=-1.,peakDrift=0.;int peakAudio=0;
     while(true){@autoreleasepool{
       CMSampleBufferRef b=[out copyNextSampleBuffer];
       if(!b)break;
       double time=CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(b));
       must(time>last,"nonmonotonic pts");
       last=time;
       if(!i){
         must(CMSampleBufferGetImageBuffer(b)!=nullptr,"decode");
         peakDrift=fmax(peakDrift,fabs(time-samples/60.));
       }
       else{
         CMBlockBufferRef mem=CMSampleBufferGetDataBuffer(b);size_t n=CMBlockBufferGetDataLength(mem);
         auto bytes=(int16_t*)malloc(n);
         must(CMBlockBufferCopyDataBytes(mem,0,n,bytes)==kCMBlockBufferNoErr,"PCM read");
         for(size_t k=0;k<n/2;k++)if(abs((int)bytes[k])>peakAudio)peakAudio=abs((int)bytes[k]);
         free(bytes);
       }
       samples+=CMSampleBufferGetNumSamples(b);
       CFRelease(b);
     }}
     printf("track %d: decoded %ld; last pts %.6f; max video drift %.9f; audio peak %d\n",i,samples,last,peakDrift,peakAudio);
     must(reader.status==AVAssetReaderStatusCompleted,"decode failed");
     if(i)must(peakAudio>0&&fabs(samples/48000.-(expected/60.))<.04,"empty or truncated audio");
     else must(samples==expected&&peakDrift<.0001,"video samples/timing");
   }
   puts("PASS H.264 and stereo audio decoded");
 }
}
