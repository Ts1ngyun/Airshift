"""Use SDK IIDs directly. Avoid a dependency on the MSVC COM support library."""
from pathlib import Path
import re,sys,hashlib,uuid
def emit(native,out):
    header=(native/'include/WebView2.h').read_text(encoding='utf-8')
    dll=native/'x64/WebView2Loader.dll'
    ids=dict((interface,uid) for uid,interface in re.findall(r'MIDL_INTERFACE\("([0-9a-fA-F-]+)"\)\s+(ICoreWebView2\w*)\s*:',header))
    wanted={'ICoreWebView2'+n for n in ('_3','Settings3','Controller2','CreateCoreWebView2EnvironmentCompletedHandler',
       'CreateCoreWebView2ControllerCompletedHandler','NavigationStartingEventHandler','NewWindowRequestedEventHandler',
       'WebMessageReceivedEventHandler','ProcessFailedEventHandler')}
    text='// Generated at build time from the installed Microsoft WebView2 SDK.\n'
    text+='static constexpr char webLoaderSHA[]="'+hashlib.sha256(dll.read_bytes()).hexdigest()+'";\n'
    text+='template<class T> inline GUID deckID();\n'
    for name in sorted(wanted):
        u=uuid.UUID(ids[name])
        data=f'0x{u.time_low:x},0x{u.time_mid:x},0x{u.time_hi_version:x},'+'{'+','.join(hex(i) for i in u.bytes[8:])+'}'
        text+='template<> inline GUID deckID<'+name+'>(){return GUID{'+data+'};}\n'
    (out/'DeckIds.inl').write_text(text,encoding='utf-8')
if __name__=='__main__':emit(*(Path(v) for v in sys.argv[1:]))
