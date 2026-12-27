/* The game's Wwise mix is left intact. A worker owns the ten effect voices. */
#define COBJMACROS
#include <objbase.h>
#include <xaudio2.h>
typedef HRESULT (WINAPI *FSCreate)(IXAudio2**,UINT32,XAUDIO2_PROCESSOR);
static int fsLoad(Byte *p,const wchar_t *name,unsigned len,unsigned expected){
 wchar_t path[1024],source[300];
 wcscpy(path,configFile);
 wchar_t *slash=wcsrchr(path,L'\\');
 if(!slash)return 0;
 DWORD size=GetEnvironmentVariableW(L"ASJM_BANK_112",source,300);
 if(size>=300)return 0;
 LONGLONG offset=0;
 if(size){
  wchar_t *end=NULL;
  offset=wcstoll(source,&end,10);
  if(end==source||*end!=L'|'||offset<0||offset>2147483647LL)return 0;
  name=end+1;
  if(wcspbrk(name,L"\\/:*?\"<>|"))return 0;
  const wchar_t *ext=wcsrchr(name,L'.');
  if(!ext)return 0;
  if(offset){
   if(_wcsicmp(ext,L".tiger")||_wcsnicmp(name,L"bigfile._mod.",13))return 0;
   *slash=0;slash=wcsrchr(path,L'\\');if(!slash)return 0;
  }else if(_wcsicmp(ext,L".pcm"))return 0;
 }
 if((size_t)(slash-path)+2+wcslen(name)>1024)return 0;
 wcscpy(slash+1,name);
 HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(file==INVALID_HANDLE_VALUE)return 0;
 LARGE_INTEGER total,at;at.QuadPart=offset;
 DWORD bytes=0;
 int valid=GetFileSizeEx(file,&total)&&(offset?total.QuadPart>=offset+len:total.QuadPart==len)&&
           SetFilePointerEx(file,at,NULL,FILE_BEGIN)&&ReadFile(file,p,len,&bytes,NULL)&&bytes==len;

 CloseHandle(file);if(!valid)return 0;
 unsigned table[256];for(unsigned i=0;i<256;i++){unsigned c=i;for(int j=0;j<8;j++)c=(c>>1)^((c&1)?0xedb88320u:0);table[i]=c;}
 unsigned crc=~0u;for(unsigned i=0;i<len;i++)crc=(crc>>8)^table[(crc^p[i])&255];
 return ~crc==expected;
}
static DWORD WINAPI fsWorker(LPVOID param){
 (void)param;
 HRESULT co=CoInitializeEx(NULL,COINIT_MULTITHREADED);
 Byte *pcm=(Byte*)HeapAlloc(GetProcessHeap(),0,FS_SIZE);
 enum { heelVoices21=10 };
 IXAudio2 *audio=NULL;IXAudio2MasteringVoice *master=NULL;IXAudio2SourceVoice *v[heelVoices21]={0};
 if(!pcm||!fsLoad(pcm,L"ASJM-Heel-Sounds.pcm",FS_SIZE,FS_CRC)){InterlockedExchange(&fsReady,-1);goto done;}
 HMODULE mod=LoadLibraryExW(L"XAudio2_9.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
 FSCreate make=mod?(FSCreate)(void*)GetProcAddress(mod,"XAudio2Create"):NULL;
 if(!make||FAILED(make(&audio,0,XAUDIO2_DEFAULT_PROCESSOR)))goto fail;
 if(FAILED(IXAudio2_CreateMasteringVoice(audio,&master,0,0,0,NULL,NULL,AudioCategory_GameEffects)))goto fail;
#ifdef ASJM_AUDIO_TEST
 if(FAILED(IXAudio2MasteringVoice_SetVolume(master,0,0)))goto fail;
#endif
 WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,48000,96000,2,16,0};
 for(int i=0;i<heelVoices21;i++){
  if(FAILED(IXAudio2_CreateSourceVoice(audio,&v[i],&fmt,0,1.f,NULL,NULL,NULL)))goto fail;
  if(FAILED(IXAudio2SourceVoice_Start(v[i],0,0)))goto fail;
 }

 InterlockedExchange(&fsReady,1);
 for(;;){
  if(WaitForSingleObject(fsSignal,INFINITE)!=WAIT_OBJECT_0)goto fail;
  for(;;){
   AcquireSRWLockExclusive(&fsLock);
   if(fs.w==fs.r){ReleaseSRWLockExclusive(&fsLock);break;}
   FNote n=fs.queue[fs.r++&15];ReleaseSRWLockExclusive(&fsLock);
   DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
#ifdef ASJM_AUDIO_TEST
   pid=GetCurrentProcessId();
#endif
   if(!fsEnabled||pid!=GetCurrentProcessId()||htime()-n.at>.080||
      n.m>=FS_MATERIALS||n.a>=FS_ACTIONS||n.l>1||n.take>=fsCounts[n.m][n.a][n.l]){
     InterlockedIncrement(&fsLost);continue;
   }
   FSample sample=fsBank[n.m][n.a][n.l][n.take];int ok=0;
   if(sample.bytes&&sample.bytes<=FS_SIZE&&sample.offset<=FS_SIZE-sample.bytes)
    for(int j=0;j<heelVoices21;j++){
     XAUDIO2_VOICE_STATE state={0};IXAudio2SourceVoice_GetState(v[j],&state,0);if(state.BuffersQueued)continue;
     XAUDIO2_BUFFER b={0};b.Flags=XAUDIO2_END_OF_STREAM;b.AudioBytes=sample.bytes;b.pAudioData=pcm+sample.offset;
     if(SUCCEEDED(IXAudio2SourceVoice_SetVolume(v[j],n.gain,0))&&SUCCEEDED(IXAudio2SourceVoice_SubmitSourceBuffer(v[j],&b,NULL))){ok=1;break;}
    }
   if(ok)InterlockedIncrement(&fsPlayed);else InterlockedIncrement(&fsLost);
  }
 }
 fail:InterlockedExchange(&fsReady,-2);
 done:
 for(int i=0;i<heelVoices21;i++)if(v[i])IXAudio2SourceVoice_DestroyVoice(v[i]);
 if(master)IXAudio2MasteringVoice_DestroyVoice(master);
 if(audio)IXAudio2_Release(audio);
 if(pcm)HeapFree(GetProcessHeap(),0,pcm);
 if(SUCCEEDED(co))CoUninitialize();
 return 0;
}
static void fsPrepare(void){
 if(!fsBound||fsReady!=0||InterlockedCompareExchange(&fsReady,2,0)!=0)return;
 HANDLE event=CreateEventW(NULL,FALSE,FALSE,NULL);
 if(!event){InterlockedExchange(&fsReady,-2);return;}
 AcquireSRWLockExclusive(&fsLock);fsSignal=event;ReleaseSRWLockExclusive(&fsLock);
 HANDLE thread=CreateThread(NULL,0,fsWorker,NULL,0,NULL);
 if(thread)CloseHandle(thread);else InterlockedExchange(&fsReady,-2);
}
