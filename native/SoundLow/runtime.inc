#ifndef HEELZ_H2
#include "bowview.h"
#endif
#include "contact.c"
static Options cfg[3];
static struct {Cloth *actor; Byte *owner; Track t; Lower lower; double when;} actors[8];
static long long seen,matched,written,lowerMatches,glutes,thighs;
static double lastUpdate,reloadAt,lastMatch[2],peaks[3];
static int status[2]={-10,-10},torso,anchors;
#ifdef HEELZ_H2
#include "native.inc"
#endif
static void record(const char *msg){
 HANDLE h=CreateFileW(statusFile,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
 if(h==INVALID_HANDLE_VALUE)return;
 DWORD n;WriteFile(h,msg,(DWORD)strlen(msg),&n,NULL);CloseHandle(h);
}
static int setupPaths(HMODULE module){
 DWORD n=GetModuleFileNameW(module,statusFile,990);
 if(!n||n>=990)return 0;
 wchar_t *p=wcsrchr(statusFile,L'\\');if(!p)return 0;
 p[1]=0;wcscpy(configFile,statusFile);wcscat(configFile,L"ASJM.ini");wcscat(statusFile,L"ASJM.log");
 return 1;
}
static int setting(int zone,const wchar_t *key,int value,int lo,int hi){
 wchar_t full[64];
 wcscpy(full,zone==0?L"":zone==1?L"Glute":zone==2?L"Thigh":L"Bow");wcscat(full,key);
 int i=(int)GetPrivateProfileIntW(L"ASJM",full,value,configFile);
 return i>=lo&&i<=hi?i:value;
}
static void options(void){
#ifdef HEELZ_H2
 slotSettings();
 InterlockedExchange(&hideKit,GetPrivateProfileIntW(L"ASJM",L"HideStowedGear",1,configFile)==1);
 hHairOn=GetPrivateProfileIntW(L"ASJM",L"HeelzHair",1,configFile)==1;
 hTrim=(int)GetPrivateProfileIntW(L"ASJM",L"HeelzTrimMM",0,configFile);if(hTrim < -15||hTrim>15)hTrim=0;
 hEnabled=GetPrivateProfileIntW(L"ASJM",L"HeelzEnabled",1,configFile)==1;
 int db=(int)GetPrivateProfileIntW(L"ASJM",L"HeelVolumeDB",0,configFile);
 dbRequest=db>=-13&&db<=12?db:0;
 fsEnabled=hEnabled&&dbRequest>=-12;
 if(fsEnabled)fsPrepare();
#endif
 bowStrict=setting(3,L"RenderGate",1,0,1);
 bowOn=setting(3,L"Enabled",1,0,1);
 lightOn=setting(3,L"Lighting",1,0,1);
 aoOn=setting(3,L"Occlusion",1,0,1);
 paintOn=setting(3,L"Paint",1,0,1);
 bowWidth=setting(3,L"WidthMM",10,3,16);
 bowBias=setting(3,L"BiasMM",0,-15,25);bowRelease=setting(3,L"ReleaseMS",65,20,180);
 for(int zone=0;zone<3;zone++){
  cfg[zone].enabled=setting(zone,L"Enabled",1,0,1);
  cfg[zone].damping=setting(zone,L"DampingPercent",43,0,150)*.01;
  cfg[zone].softness=setting(zone,L"SoftnessPercent",80,40,200)*.01;
  cfg[zone].gain=setting(zone,L"GainPercent",26,0,200)*.01;
  cfg[zone].limit=setting(zone,L"TravelMM",26,4,26);
 }
}
static void clothPose(Cloth *c){
 int n=c?c->n:0;
 int usable=(n==1||n==2||n==3||n==4||n==6||n==12||n==20)&&c->def&&c->owner&&c->parts;
 int valid=(n==6||n==12)&&usable&&(((*((Byte*)c+0xd8))&8)||*((Byte*)c+0xd9));
#ifdef HEELZ_H2
 if(n==1&&usable)hHeadPose(c,0);
#endif
 publish(c);
#ifdef HEELZ_H2
 if(n==1&&usable)hHeadPose(c,1);
#endif
 int region=n==12;
 int model=valid?(region?lower_id(c->def):identify(c->def)):0;
 int ext=0;
#ifdef HEELZ_H2
 const HRig *rig=usable&&n==2?altMatch(c):NULL;
 ext=rig!=NULL;
#endif
 const BowProfile *bow=!ext&&usable&&!model&&n!=12?bow_id(c->def,n):NULL;
 if(model||bow||ext)AcquireSRWLockExclusive(&lock);
 else if(!TryAcquireSRWLockExclusive(&lock))return;
 LARGE_INTEGER tick;QueryPerformanceCounter(&tick);double now=tick.QuadPart/(double)frequency.QuadPart;
 seen++;
 int rc=-10,dirty=seen==1;
#ifdef HEELZ_H2
 if(rig){
  if(now>=reloadAt){options();reloadAt=now+1;}
  Byte *pose=hptr(c->owner,0xe0);
  Matrix *p=pose?*(Matrix**)(pose+0x70):NULL;
  hpublishRig(c->owner,1,p,p!=NULL,now,hEnabled,rig);
 }
#endif
 if(bow){
  Byte *p=*(Byte**)(c->owner+0xe0);
  viewTrack(c->owner,now);
  capture(bow,c->owner,p?*(Matrix**)(p+0x70):NULL,now);
 }
 if(model){
  if(region)lowerMatches++;else{matched++;torso=model;anchors=c->def->strips->m->count;}
  lastMatch[region]=now;
  if(now>=reloadAt){options();reloadAt=now+1;}
  Byte *pose=*(Byte**)(c->owner+0xe0);
  Matrix *bones=pose?*(Matrix**)(pose+0x70):NULL;
  int ready=bones!=NULL;
  for(int j=0;j<n;j++)if(!c->parts[j]||*(int*)(c->parts[j]+0xbf8)!=2)ready=0;
  if(ready){
   int ix=0;
   for(int j=0;j<8;j++){
    if(actors[j].actor==c&&actors[j].owner==c->owner){ix=j;break;}
    if(actors[j].when<actors[ix].when)ix=j;
   }
   if(actors[ix].actor!=c||actors[ix].owner!=c->owner){
    memset(&actors[ix],0,sizeof(actors[ix]));actors[ix].actor=c;actors[ix].owner=c->owner;
   }
   actors[ix].when=now;
   if(region){
    Lower *l=&actors[ix].lower;
    rc=lower_step(l,c->def,bones,cfg+1,now);
    if(rc>0){glutes+=!!(rc&1);thighs+=!!(rc&2);}
    peaks[1]=l->peak[0];peaks[2]=l->peak[1];
   }else{
    Track *t=&actors[ix].t;
    rc=solve(t,c->def,bones,model,cfg,now);
    contact(t,bones,c->def->strips[0].m[0].bone,rc,now,c->def->strips[0].m[0].anchors[0].weight==.75006103515625f);
    if(rc>0)written++;
    peaks[0]=t->peak;
   }
  }else rc=-6;
#ifdef HEELZ_H2
  hpublish(c->owner,region,bones,ready,now,hEnabled);
#endif
  dirty|=status[region]!=rc;status[region]=rc;
 }
 for(int j=0;j<2;j++)if(now-lastMatch[j]>2&&status[j]!=-10){
  status[j]=-10;dirty=1;
 }
 static int oldPhase=-1;
 int phase=status[0]==1&&now-lastBowTime<.10?tracking:0;
 if(dirty||now-lastUpdate>((ext||status[0]!=-10||status[1]!=-10)?1:12)||(phase!=oldPhase&&now-lastUpdate>.25)){
  oldPhase=phase;
  char buf[3400];
  snprintf(buf,sizeof(buf),"tick=%llu cloth=%lld match=%lld writes=%lld torso=%d state=%d enabled=%d peak_mm=%.2f lower_match=%lld lower=%d glutes=%lld thighs=%lld glute_mm=%.2f thigh_mm=%.2f glute_on=%d thigh_on=%d anchors=%d\r\n",
    (unsigned long long)GetTickCount64(),seen,matched,written,torso,status[0],cfg[0].enabled,peaks[0],lowerMatches,status[1],glutes,thighs,peaks[1],peaks[2],cfg[1].enabled,cfg[2].enabled,anchors);
  size_t len=strlen(buf)-2;
  snprintf(buf+len,sizeof(buf)-len," grid=%d bow=%s phase=%d calls=%lld samples=%lld touches=%lld depth=%.2f max=%.2f gap=%.1f grip=%.1f,%.1f,%.1f center=%.1f,%.1f,%.1f low=%.1f,%.1f,%.1f high=%.1f,%.1f,%.1f contact=%d\r\n",
   detailBody,phase?bowName:"none",phase,bowCalls,bowFrames,touches,depthNow,depthMax,minGap,
   trace[7][0],trace[7][1],trace[7][2],trace[3][0],trace[3][1],trace[3][2],
   trace[0][0],trace[0][1],trace[0][2],trace[6][0],trace[6][1],trace[6][2],bowOn);
  len=strlen(buf)-2;
  snprintf(buf+len,sizeof(buf)-len," baked=%d routed=%lld shift=%.2f lift=%.2f tension=%.2f raw=%.1f,%.1f,%.1f lighting=%d shading=%d litframes=%lld\r\n",
   fix.key!=NULL,routed,moveMM,extraMM,taut,rawCenter[0],rawCenter[1],rawCenter[2],lightOn,status[0]==1&&lightActive,lightFrames);
  len=strlen(buf)-2;
  snprintf(buf+len,sizeof(buf)-len," ao=%d cavity=%.3f aoframes=%lld\r\n",aoOn,status[0]==1?aoPeak:0.,aoFrames);
  len=strlen(buf)-2;
  snprintf(buf+len,sizeof(buf)-len," paint=%d fade=%.3f painted=%lld\r\n",paintOn,status[0]==1?paintPeak:0.,paintFrames);
  len=strlen(buf)-2;
  snprintf(buf+len,sizeof(buf)-len," gun=%d grasp=%d griperr=%.3f\r\n",weaponGrip,gripIndex,gripError);
#ifdef HEELZ_H2
  hreport(buf,sizeof(buf),now);
  len=strlen(buf)-2;
  snprintf(buf+len,sizeof(buf)-len," heelAudio=%ld heelPlayed=%ld heelDropped=%ld\r\n",fsReady,fsPlayed,fsLost);
  len=strlen(buf)-2;
  snprintf(buf+len,sizeof(buf)-len," native_upper=%d native_lower=%d upper_frames=%llu lower_frames=%llu upper_mm=%.3f lower_mm=%.3f\r\n",nativeUpper,nativeLower,updates[0],updates[1],nativeAmp[0],nativeAmp[1]);
#endif
  len=strlen(buf)-2;
  AcquireSRWLockShared(&viewLock);
  snprintf(buf+len,sizeof(buf)-len," bow_gate=%d bow_render=%d bow_hold=%d bow_draws=%llu bow_denied=%llu\r\n",bowStrict,viewRecent,viewLocked,viewCount,viewDenied);
  ReleaseSRWLockShared(&viewLock);
  record(buf);lastUpdate=now;
 }
 ReleaseSRWLockExclusive(&lock);
}
