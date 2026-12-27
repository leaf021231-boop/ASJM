/* SOTTR 492. Animation observers feed an independent presentation pass.
   Head-only strand inputs are handled separately in head.h. */
#pragma once
#include "h2pose.h"
#include "fit.h"
#include "wear.h"
#include "routes.inc"
#include "bowview.h"
static int hTrim;
typedef uint64_t HId;
static Byte *hImage;
static int hInstalled,hEnabled=1;
static SRWLOCK hLock=SRWLOCK_INIT;
static volatile LONG hAny,hActive;
typedef struct {HId path[8];int n;double time;} HOwner;
typedef struct {const HProfile *p;HId source;float w;double phase,time;} HChoice;
typedef struct {
 HOwner chest,legs;
 HFit fit;
 int action,actId,lastMode,lastId;float actionWeight;
 double actionTime;
 unsigned long long shoeOnly,actions,climbs,wearFail;
 Matrix anchor[9]; int anchorId,mode,stepBlock;
 double knownAt,stepTime;
 unsigned long long holds,bridges,adapted,bad,noMotion,weak;

 HId root;
 HChoice input,prior;
 HChange current,previous;
 double blocked,clock,alpha,error;
 int code,latest,selected;float weight;
 int lastScene,lastBody,reason;
 unsigned long long camCount,nodeCount,sceneCount;
 unsigned long long shoeDraws,observed,recognized,solves,draws,lowDraws,highDraws,otherDraws,cinema;
} HRuntime;
static HRuntime hz;
static double htime(void){LARGE_INTEGER q;QueryPerformanceCounter(&q);return q.QuadPart/(double)frequency.QuadPart;}
static Byte *hptr(Byte *p,int i){return *(Byte**)(p+i);}
static HId hid(Byte *p){return *(HId*)(p+0x110);}
static Byte *hinstance(HId id){
 uint32_t k=(uint32_t)id;if(!id||k>=20000)return NULL;
 Byte *p=hImage+0x301d0c0+0x120*(size_t)k;
 return hid(p)==id?p:NULL;
}
static HId hparent(Byte *p){
 Byte *link=hptr(p,0xe8);
 return link?*(HId*)(link+0xb0):0;
}
static HOwner hpath(Byte *p,double now){
 HOwner o={0};o.time=now;
 while(p&&o.n<8){
  HId id=hid(p);if(!id||p!=hinstance(id))break;
  o.path[o.n++]=id;
  p=hinstance(hparent(p));
 }
 return o;
}
static int hcontains(const HOwner *o,HId id){for(int j=0;j<o->n;j++)if(o->path[j]==id)return 1;return 0;}
static HId hcommon(const HOwner *a,const HOwner *b){
 for(int j=0;j<a->n;j++)if(hcontains(b,a->path[j]))return a->path[j];
 return 0;
}
#include "head.h"
static const int hIndices[]={5,6,7,8,9,35,36,37,38};
static void hAnchor(const Matrix *legs,int id){
 for(int i=0;i<9;i++)hz.anchor[i]=legs[hIndices[i]];
 hz.anchorId=id;
}
static int hFrozen(const Matrix *legs){
 if(!hz.anchorId||!hz.current.id)return 0;
 double scale=hlen(hr(hz.anchor,0));
 for(int i=0;i<9;i++){
  const Matrix *a=hz.anchor+i,*b=legs+hIndices[i];
  if(!(hlen(hsub(hr(a,3),hr(b,3)))<scale*1.75))return 0;
  for(int k=0;k<3;k++)if(!(hlen(hsub(hr(a,k),hr(b,k)))<.09*scale))return 0;
 }
 return 1;
}
static void hrelease(int reason){
 hz.anchorId=hz.mode=0;hz.knownAt=0;hz.selected=0;hz.weight=0;

 hz.current=(HChange){0};hz.previous=hz.current;hz.alpha=0;hz.code=reason;
 InterlockedExchange(&hActive,0);
}
static void hcutLocked(double now){
 hz.action=hz.lastMode=hz.lastId=0;hz.blocked=now+.35;hz.cinema++;hz.input=(HChoice){0};hz.prior=hz.input;
 hrelease(3);
}
static void hcut(void){
 if(!hAny)return;
 AcquireSRWLockExclusive(&hLock);hz.camCount++;hcutLocked(htime());ReleaseSRWLockExclusive(&hLock);
}
static uintptr_t (*hAnimBase)(Byte*,Byte*);
static uintptr_t (*hCineBase)(Byte*,Byte*);
static uintptr_t (*hCameraBase)(Byte*);
static uintptr_t hCamera(Byte *cam){
 if(cam[0x38]&1)hcut();
 return hCameraBase(cam);
}
static uintptr_t hCine(Byte *node,Byte *ctx){
 // NPCs and scripted props evaluate cinematic nodes in normal gameplay.
 // Only a fragment of this Tactical actor, or the active timeline camera,
 // can remove the player's pose. The stock node owns this context.
 if(hAny&&*(float*)(ctx+0x14)>.00001f){
  Byte *graph=hptr(ctx,0),*who=graph?hptr(graph,0x18):NULL;
  if(who){
   HId id=hid(who);
   AcquireSRWLockExclusive(&hLock);
   if(hcontains(&hz.legs,id)||hcontains(&hz.chest,id)){
    hz.nodeCount++;hcutLocked(htime());
   }
   ReleaseSRWLockExclusive(&hLock);
  }
 }
 return hCineBase(node,ctx);
}
#include "movement.inc"
#include "quiet7.inc"
static double quietUntil7;
static volatile LONG dbRequest,fsEnabled;
enum { RUN=2,SPRINT=3 };
#include "jump5.h"
#include "wall22.h"
static uintptr_t hAnim(Byte *node,Byte *ctx){
 // The base graph path calls the normal fragment getter, which returns node+48.
 // Cinematic/dialogue subclasses have other storage and never qualify.
 if(!hAny||hptr(node,0)!=hImage+0x107e1c8)return hAnimBase(node,ctx);
 float weight=*(float*)(ctx+0x14);
 Byte *clip=hptr(node,0x48);
 if(clip&&weight>.00001f&&weight<=1.001f){
  int id=*(uint16_t*)(clip+0x3c);
  const HProfile *p=hpGet(id);
  int scene=hpScene(id);
  Byte *graph=hptr(ctx,0),*who=hptr(graph,0x18);
  if(who){
   HId idOwner=hid(who);
   AcquireSRWLockExclusive(&hLock);
   if(hcontains(&hz.legs,idOwner)||hcontains(&hz.chest,idOwner)){
    hz.observed++;
    if(!scene&&weight>.035&&quiet7(id))quietUntil7=htime()+.24;
    if(!scene)notice5(id,weight,htime());
    int family=hFamily(id);
    if(family&&weight>.06f){
     double stamp=htime();
     if(stamp-hz.actionTime>.04||weight>=hz.actionWeight){
      hz.action=family;hz.actId=id;hz.actionWeight=weight;hz.actionTime=stamp;
      if(!scene&&(family==5||family==6||family==11))observeWall22(id,clip,node,graph,stamp);
     }
     if(family==3){hz.stepTime=stamp+.08;hz.stepBlock=id;}
    }
    if(weight>.35f&&*(uint16_t*)(clip+0x42)>=140&&*(uint16_t*)(clip+0x3e)>2&&id!=15441&&id!=15442&&id!=15443&&id!=15786)hz.lastBody=id;
    if(scene){hz.lastScene=id;hz.sceneCount++;hcutLocked(htime());}
    else if(p&&*(uint16_t*)(clip+0x3e)==p->n&&*(uint16_t*)(clip+0x40)==p->step&&*(uint16_t*)(clip+0x42)==p->bones){
     int slot=*(int*)(node+0x38);
     Byte *pose=slot>=0?hptr(hptr(graph,0),8*slot):NULL;
     if(pose){
      double phase=*(float*)(pose+0xcc)/(double)p->step;
      if(isfinite(phase)&&phase>=0){
       if(p->loop&&phase>=p->n)phase=fmod(phase,p->n);
       else phase=fmin(phase,p->n-1);
       double now=htime();hz.recognized++;
       if(weight>=hz.input.w||now-hz.input.time>.020)
        hz.input=(HChoice){p,idOwner,weight,phase,now};
      }
     }
    }else if(weight>.1f&&*(uint16_t*)(clip+0x3e)>2)hz.latest=id;
   }
   ReleaseSRWLockExclusive(&hLock);
  }
 }
 return hAnimBase(node,ctx);
}
typedef uintptr_t (*HPalette)(Byte*,Matrix*,Byte*,unsigned,unsigned char,Matrix**,Matrix**);
typedef uintptr_t (*HRoot)(Byte*,Matrix*,unsigned,unsigned);
static HPalette hPrepare;
static HRoot hNowRoot,hPrevRoot;
static unsigned (*hCount)(Byte*);
typedef struct { _Alignas(16) Matrix now[1024],prev[1024]; } HScratch;
static _Thread_local HScratch hScratch;
#include "surface.h"
#include "audio4.h"
#include "wallaudio22.h"
#include "gear.h"
#include "wardrobe.h"
static void hpublishRig(Byte *owner,int region,Matrix *bones,int ready,double now,int enable,const HRig *rig){
 if(!hInstalled)return;
 HOwner o=hpath(owner,now);
 AcquireSRWLockExclusive(&hLock);
 Matrix canonical[79];
 if(region){
  if(altLeg!=rig){hrelease(1);hz.root=0;hz.prior=(HChoice){0};hz.input=hz.prior;hz.chest=(HOwner){0};gear.valid=0;}
  altLeg=rig;
  if(rig){
   if(o.n<2){hz.root=0;hrelease(1);goto end;}
   altTime=now;altSamples++;
   hz.chest=(HOwner){.n=1,.time=now,.path={o.path[1]}};
   if(bones&&ready){hGather(canonical,bones,rig);bones=canonical;}else ready=0;
  }
 }
 HOwner *slot=region?&hz.legs:&hz.chest;
 if(slot->path[0]!=o.path[0]){
  hrelease(1);hz.action=hz.lastMode=hz.lastId=0;hz.input=(HChoice){0};hz.prior=hz.input;hz.root=0;
 }
 *slot=o;
 gearPose(region,bones,ready,now);
 if(region&&enable&&ready&&o.n>=2&&!hz.root)hz.root=o.path[1];
 if(!enable||!ready||!o.n){
  hz.action=hz.lastMode=hz.lastId=0;
  hrelease(enable?1:2);hz.input=(HChoice){0};hz.prior=hz.input;
  if(!enable)InterlockedExchange(&hAny,0);
  goto end;
 }
 InterlockedExchange(&hAny,1);
 if(!region)goto end;
 HId root=hcommon(&hz.legs,&hz.chest);
 if(!root||(now-hz.chest.time>.14&&!(root==hz.root&&hFrozen(bones)))){hrelease(1);goto end;}
 if(hz.root!=root){hrelease(1);hz.root=root;}
 if(now<hz.blocked){hrelease(3);hz.input=(HChoice){0};goto end;}
 double dt=now-hz.clock;
 if(dt>=0&&dt<.001)goto end;
 hz.clock=now;
 HChoice pick=hz.input;hz.input=(HChoice){0};
 int eligible=pick.p&&now-pick.time<.105&&pick.w>=.065f&&
    (hcontains(&hz.legs,pick.source)||hcontains(&hz.chest,pick.source));
 int act=now-hz.actionTime<.10?hz.action:0,id=hz.actId;
 float aw=hz.actionWeight;
 hz.action=0;hz.actionWeight=0;
 if(now<hz.stepTime){act=3;id=hz.stepBlock;aw=1;}
 if(eligible&&act&&aw<.35&&pick.w>aw)act=0;
 if(eligible&&act==9&&pick.w>=.40)act=0;
 int mode=0;
 hz.mode=0;
 if(!eligible&&!act&&hz.prior.p&&hFrozen(bones)){
  pick=hz.prior;hz.mode=2;hz.holds++;mode=hz.lastMode;id=hz.lastId;
 }else if(act){
  mode=act;hz.mode=act;
  pick=(HChoice){hpGet(1440),hz.root,aw,0,now};
 }else if(!eligible){
  if(hz.current.id&&hz.prior.p&&now-hz.knownAt<=.16){
   pick=hz.prior;hz.mode=1;hz.bridges++;mode=hz.lastMode;id=hz.lastId;
  }else{
   hz.noMotion++;mode=12;id=hz.lastBody;hz.mode=12;
   pick=(HChoice){hpGet(1440),hz.root,1,0,now};
  }
 }else if(pick.w<.50f)hz.weak++;
 if(hz.mode!=1&&hz.mode!=2){
  hz.lastMode=mode;hz.lastId=id;hz.prior=pick;
  if(act||eligible)hz.knownAt=now;
  hAnchor(bones,pick.p->id);
 }
 hz.selected=mode?id:pick.p->id;hz.weight=pick.w;hz.error=0;
 if(!wallTick22(hz.selected,hz.mode,now))extra5(bones,hz.selected,hz.mode,now);
 audio4(bones,hz.selected,hz.mode,now);
 int floating=mode==10||mode==11||mode==6;
 /* Neutral and cover aim often replace the entire base graph. Use the live
    sole, never require that the game continue publishing a walk clip. */
 if(mode==12){
  HV pel=hr(bones+5,2);
  double sc=hlen(pel);
  if(!(sc>.0001&&pel.z>.35*sc&&fmax(hr(bones+6,3).z-hr(bones+8,3).z,hr(bones+35,3).z-hr(bones+37,3).z)>20*sc))floating=1;
 }
 if(floating){
  int route=hz.mode,selected=hz.selected;hrelease(7);
  hz.mode=route;hz.selected=selected;hz.lastMode=mode;
  goto end;
 }
 double next=fmin(1,hz.alpha+hclipd(dt/.11,.001,.36));
 HChange change;
 if(!hFitAction(mode,&change,bones,pick.p,pick.phase,next,&hz.error,&hz.fit,
   hz.alpha>=1?hz.current.mm:0,dt,hTrim)){
  int route=hz.mode,selected=hz.selected;hz.bad++;hrelease(5);
  hz.mode=route;hz.selected=selected;goto end;
 }
 if(mode)hz.actions++;
 hz.adapted+=hz.fit.adapted;
 hz.previous=hz.current;hz.current=change;hz.alpha=next;hz.code=6;hz.solves++;
 InterlockedExchange(&hActive,1);
end:
 ReleaseSRWLockExclusive(&hLock);
}
static void hpublish(Byte *owner,int region,Matrix *bones,int ready,double now,int enable){
 hpublishRig(owner,region,bones,ready,now,enable,NULL);
}
static void hWearDraw(Byte *owner,Matrix **prev,Matrix **curr,unsigned n){
 if(!owner||!*curr||n<42||n>1024||!hEnabled||!hAny)return;
 HId id=hid(owner);
 AcquireSRWLockShared(&hLock);
 int matched=hz.root&&hz.legs.n&&id&&id==hz.legs.path[0]&&hcontains(&hz.legs,hz.root);
 const HRig *rig=altLeg;
 int climb=hz.lastMode==6&&hz.code!=3;
 ReleaseSRWLockShared(&hLock);
 if(!matched)return;
 Byte *model=hptr(owner,0x80);if(!model)return;
 unsigned count=hCount(model);if(count>n)count=n;
 Matrix *source=*curr;
 int ok=hWardrobeCopy(hScratch.now,source,count,NULL,1,rig,climb);
 if(ok){
  *curr=hScratch.now;
  if(*prev==source)*prev=*curr;
  else if(*prev)*prev=hWardrobeCopy(hScratch.prev,*prev,count,NULL,1,rig,climb)?hScratch.prev:*curr;
 }
 AcquireSRWLockExclusive(&hLock);
 if(ok){hz.shoeDraws++;hz.shoeOnly++;hz.climbs+=climb;}else hz.wearFail++;
 ReleaseSRWLockExclusive(&hLock);
}
static uintptr_t hDrawCore(Byte *drawable,Matrix *initial,Byte *dest,unsigned n,unsigned char history,Matrix **prev,Matrix **curr){
 uintptr_t status=hPrepare(drawable,initial,dest,n,history,prev,curr);
 if(n>1024)return status;
 Byte *item=hptr(drawable,8);
 if(item&&n>1&&*curr&&(viewMask&viewBit(item)))viewSubmit(item,htime());
 if(gearDraw(item,dest,n,prev,curr))return status;
 if(!hActive){
  hWearDraw(item,prev,curr,n);
  /* A cinematic can start in between head publication and skinning.
     A pending head submission must return to its unshifted mesh too. */
  if(!hHadHead||n<17||!*curr)return status;
  Byte *obj=hptr(drawable,8);if(!obj)return status;
  HId id=hid(obj);
  AcquireSRWLockShared(&hLock);
  int undo=id&&id==hair.owner;
  ReleaseSRWLockShared(&hLock);
  if(!undo)return status;
  Byte *mdl=hptr(obj,0x80);if(!mdl)return status;
  unsigned nc=hCount(mdl);if(nc>n)nc=n;if(nc<17)return status;
  HChange zero={0};Matrix *orig=*curr;
  memcpy(hScratch.now,orig,nc*sizeof(Matrix));
  hHeadDisplay(id,hScratch.now,orig,nc,&zero);
  *curr=hScratch.now;
  if(*prev==orig)*prev=*curr;
  else if(*prev){
   memcpy(hScratch.prev,*prev,nc*sizeof(Matrix));
   hHeadDisplay(id,hScratch.prev,*prev,nc,&zero);
   *prev=hScratch.prev;
  }
  return status;
 }
 Byte *owner=hptr(drawable,8);
 if(!owner)return status;
 HId who=hid(owner),root;
 AcquireSRWLockShared(&hLock);root=hz.root;ReleaseSRWLockShared(&hLock);
 if(!root||!who)return status;
 Byte *walk=owner;
 for(int j=0;j<8&&walk&&hid(walk)!=root;j++)walk=hinstance(hparent(walk));
 if(!walk||hid(walk)!=root)return status;
 double now=htime();HChange a,b;int lower;
 AcquireSRWLockExclusive(&hLock);
 int stale=now-hz.clock>.09||now-hz.chest.time>.18;
 if(!hz.current.id||!hActive||hz.root!=root||now<hz.blocked||
   (stale&&(!hz.anchorId||(who==hz.legs.path[0]&&(!*curr||n<39||!hFrozenRig(*curr,n)))))){
  ReleaseSRWLockExclusive(&hLock);hWearDraw(item,prev,curr,n);return status;
 }
 a=hz.current;b=hz.previous;lower=who==hz.legs.path[0];
 const HRig *rig=altLeg;
 int head=who==hair.owner;hz.draws++;if(lower)hz.lowDraws++;else if(who==hz.chest.path[0])hz.highDraws++;else hz.otherDraws++;
 ReleaseSRWLockExclusive(&hLock);
 // The stock caller consumes these temporary arrays synchronously in its
 // skinning pass (428100). That pass starts at index 1. Refresh index 0
 // separately with the stock current/previous root packers.
 Matrix *src=*curr,*old=*prev;
 if(n>1){
  Byte *model=hptr(owner,0x80);if(!model||!src)return status;
  unsigned count=hCount(model);if(count>n)count=n;
  if(count<1||count>1024)return status;
  HScratch *buf=&hScratch;
  if(!hWardrobeCopy(buf->now,src,count,&a,lower,rig,0))return status;
  if(lower&&count>=42){
   AcquireSRWLockExclusive(&hLock);hz.shoeDraws++;ReleaseSRWLockExclusive(&hLock);
   if(!b.id)b=a;
  }
  if(head)hHeadDisplay(who,buf->now,src,count,&a);
  *curr=buf->now;
  if(old==src)*prev=buf->now;
  else if(old){hWardrobeCopy(buf->prev,old,count,&b,lower,rig,0);if(head)hHeadDisplay(who,buf->prev,old,count,&b);*prev=buf->prev;}
 }
 Byte *native=hptr(dest,8);
 _Alignas(16) Matrix r,s;
 memcpy(&r,native+0x50,sizeof(r));memcpy(&s,native+0x10,sizeof(s));
 hset(&r,3,hadd(hr(&r,3),a.delta));
 hset(&s,3,hadd(hr(&s,3),old&&old!=src?b.delta:a.delta));
 hNowRoot(dest,&r,0,1);hPrevRoot(dest,&s,0,1);
 return status;
}
static int hcontainsPath(Byte *item,HId id,double now){HOwner o=hpath(item,now);return hcontains(&o,id);}
#include "switch.h"
static void hreport(char *buf,size_t cap,double now){
 AcquireSRWLockShared(&hLock);
 int code=!hInstalled?0:!hEnabled?2:now<hz.blocked?3:
           now-hz.clock>.14||now-hz.chest.time>.18?1:hz.code;
 size_t i=strlen(buf)-2;
 snprintf(buf+i,cap-i," h2=%d hclip=%d hmm=%.2f hw=%.3f herr=%.1f hsteps=%llu hdraw=%llu hlegs=%llu hchest=%llu hparts=%llu hseen=%llu hknown=%llu hlast=%d hcut=%llu hlink=%d,%d,%d\r\n",
  code,hz.selected,code==6?hz.current.mm+hTrim*hz.current.blend:0.,hz.weight,hz.error,hz.solves,hz.draws,hz.lowDraws,hz.highDraws,hz.otherDraws,hz.observed,hz.recognized,hz.latest,hz.cinema,hz.chest.n,hz.legs.n,!!hz.root);
 i=strlen(buf)-2;
 snprintf(buf+i,cap-i," hcam=%llu hnode=%llu hscene=%llu hsid=%d hbody=%d shoes=20/110 shoe_draws=%llu\r\n",
   hz.camCount,hz.nodeCount,hz.sceneCount,hz.lastScene,hz.lastBody,hz.shoeDraws);
 i=strlen(buf)-2;
 snprintf(buf+i,cap-i," rev=27 worn_only=%llu livefit=%llu climbs=%llu wear_fail=%llu route=%d fit=%.2f holds=%llu bridges=%llu adapted=%llu weak=%llu bad=%llu empty=%llu step=%d trim=%d rgap=%.2f lgap=%.2f rtip=%.2f rpad=%.2f ltip=%.2f lpad=%.2f hair_on=%d hair_seen=%llu hair_found=%llu hair_sent=%llu hair_draw=%llu hair_guard=%llu hair_undo=%llu hair_mm=%.2f\r\n",
   hz.shoeOnly,hz.actions,hz.climbs,hz.wearFail,hz.mode,hz.fit.phaseError,hz.holds,hz.bridges,hz.adapted,hz.weak,hz.bad,hz.noMotion,
   now<hz.stepTime?hz.stepBlock:0,hTrim,hz.fit.gap[0],hz.fit.gap[1],hz.fit.tip[0],hz.fit.pad[0],
   hz.fit.tip[1],hz.fit.pad[1],hHairOn,hair.probes,hair.found,hair.published,hair.matched,hair.guard,hair.restored,hair.dy);
 i=strlen(buf)-2;
 snprintf(buf+i,cap-i," slots=%d pick=%ld harness=%d shown=%llu hidden=%llu outfit=%d outfithits=%llu kit=%d kitrigid=%llu kitskin=%llu kithand=%llu kitbow=%llu kitskip=%llu\r\n",hasSlots,slotMask,hasHarness,strapOn,strapOff,altLeg&&now-altTime<2?altLeg->model:0,altSamples,(int)hideKit,gear.rigid,gear.skinned,gear.hand,gear.bow,gear.skip);
 ReleaseSRWLockShared(&hLock);
}
#ifndef H2_TEST
static int hstart(Byte *base){
 if(memcmp(base+0x157ee0,"\x48\x89\x5c\x24\x08\x48\x89\x74\x24\x10",10)||
    memcmp(base+0x157230,"\x40\x55\x57\x41\x56\x48\x8d\xac\x24\x20\xfe\xff\xff",13)||
    memcmp(base+0x4182d0,"\x4c\x8b\xdc\x53\x48\x81\xec\xc0\x00\x00\x00",11)||
    memcmp(base+0x43d150,"\x48\x89\x5c\x24\x10\x48\x89\x6c\x24\x18",10)||
    memcmp(base+0x43d03f,"\xe8\x0c\x01\x00\x00",5)||
    memcmp(base+0x2ba740,"\x48\x89\x6c\x24\x10",5)||
    memcmp(base+0x2bac80,"\x48\x89\x6c\x24\x10",5)||
    memcmp(base+0x274440,"\x48\x8b\x41\x08\x48\x8b\x48\x60",8)||
    hptr(base+0x107e1c8,0xd8)!=base+0x370d10)return 0;
 hImage=base;hAnimBase=(void*)(base+0x157ee0);hCineBase=(void*)(base+0x157230);
 hCameraBase=(void*)(base+0x4182d0);hPrepare=(void*)(base+0x43d150);
 hNowRoot=(HRoot)(base+0x2ba740);hPrevRoot=(HRoot)(base+0x2bac80);hCount=(void*)(base+0x274440);
 LONG e=DetourTransactionBegin();if(e)return 0;
 e=DetourAttach((PVOID*)&hAnimBase,(PVOID)hAnim);
 if(!e)e=DetourAttach((PVOID*)&hCineBase,(PVOID)hCine);
 if(!e)e=DetourAttach((PVOID*)&hCameraBase,(PVOID)hCamera);
 if(!e)e=DetourAttach((PVOID*)&hPrepare,(PVOID)hDraw);
 if(e){DetourTransactionAbort();return 0;}
 return DetourTransactionCommit()==0;
}
#endif
