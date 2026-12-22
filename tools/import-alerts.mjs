// Offline conversion of the nine supplied Wwise media objects.
// Pass a folder containing the extracted Content tree. No codec ships in the player.
import {readFileSync,writeFileSync,globSync} from 'node:fs'
import assert from 'node:assert/strict'
import {convertWwiseRiffToOgg,getPackedCodebooks} from 'ww2ogg-ts'
import {OggVorbisDecoder} from '@wasm-audio-decoders/ogg-vorbis'
const ids=[875881470,426771474,65960749,732761059,544176213,12554961,268727452,768089127,418048168]
const source=globSync('**/Media/**/*.ubulk',{cwd:process.argv[2]})
const media={}
for(const id of ids){
 const paths=source.filter(f=>f.endsWith('/'+id+'.ubulk'))
 assert.equal(paths.length,1)
 const b=readFileSync(process.argv[2]+'/'+paths[0])
 assert.equal(b.readUInt32LE(4)+8,b.length)
 const n=b.readUInt32LE(44)
 const {ogg}=convertWwiseRiffToOgg(b,{codebooks:getPackedCodebooks('aoTuV_603')})
 const decoder=new OggVorbisDecoder()
 await decoder.ready
 const {sampleRate,channelData,samplesDecoded,errors}=await decoder.decodeFile(ogg)
 decoder.free()
 assert.equal(errors.length,0)
 assert.equal(sampleRate,b.readUInt32LE(24))
 assert.ok(samplesDecoded>=n&&samplesDecoded-n<2048)
 // Trim Vorbis end padding to the original sample count. Pan in WebAudio.
 const pcm=new Float32Array(n)
 let peak=0
 for(let i=0;i<n;i++){
  pcm[i]=(channelData[0][i]+channelData[1][i])*.5
  peak=Math.max(peak,Math.abs(pcm[i]))
 }
 assert.ok(peak>.002)
 const buf=Buffer.alloc(2*n)
 for(let i=0;i<n;i++){
  const edge=Math.min(1,i/48,(n-1-i)/48)
  buf.writeInt16LE(Math.round(pcm[i]*edge*30000/peak),2*i)
 }
 media[id]={sampleRate,n,pcm:buf.toString('base64')}
 console.log(id,sampleRate,n,peak.toFixed(3))
}
const dest=new URL('../assets/audio/alerts213.json',import.meta.url)
const result=JSON.stringify(media)+'\n'
if(process.argv.includes('--check'))assert.ok(result===readFileSync(dest,'utf8'))
else writeFileSync(dest,result)
