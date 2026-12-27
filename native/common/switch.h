typedef struct {unsigned short slot,driver;HV bias;} StrapDriver;
typedef struct {int model,n,top,group;int key[11],count;StrapDriver drivers[40];} OutfitSwitch;
#include "switch.inc"
#include "native_map.inc"
#include "access.h"
static int hasHarness=0;
static unsigned long long strapOn,strapOff;
static int familyIndex(const HRig *a){return !a?0:a-wardrobe<3?1:(int)(a-wardrobe)-1;}
static const OutfitSwitch *layoutFor(unsigned n,int upper,int group){
 for(int i=0;i<HCOUNT(layouts);i++){
  const OutfitSwitch *z=layouts+i;
  if(z->top!=upper||z->group!=group)continue;
  if(n==z->n||(!upper&&group&&n==z->n+4))return z;
 }
 return NULL;
}
// Restore a packed harness vertex about its donor joint. Shoe, body and
// contact vertices never use the destination slots.
static void restoreStraps(Matrix *out,const Matrix *src,unsigned n,const OutfitSwitch *z,int show){
 if(out!=src)memcpy(out,src,sizeof(Matrix)*n);
 HV inside=hr(src+(z->top?6:3),3);
 for(int k=0;k<z->count;k++){
  const StrapDriver *d=z->drivers+k;
  Matrix *to=out+d->slot;const Matrix *from=src+d->driver;
  if(!show){gearShrink(to,from,inside);continue;}
  *to=*from;
  hset(to,3,hadd(hr(from,3),hworld(from,d->bias,1.)));
  for(int j=0;j<3;j++)hset(to,j,hmul(hr(from,j),16.));
 }
}
static void alternateGear(const OutfitSwitch *z,Matrix *m,HId id,double now,int shifted){
 int *idx=(int*)z->key;double sc=hlen(hr(m+6,0));
 if(!(sc>.0001&&sc<10))return;
 double spine=hlen(hsub(hr(m+idx[3],3),hr(m+idx[0],3)))/sc;
 double span=hlen(hsub(hr(m+idx[4],3),hr(m+idx[5],3)))/sc;
 if(!(spine>18&&spine<55&&span>6&&span<28))return;
 HV off=shifted&&hActive?hz.current.delta:hv(0,0,0);
 for(int i=0;i<6;i++){
  gear.anchor[i]=m[idx[i]];
  hset(gear.anchor+i,3,hsub(hr(m+idx[i],3),off));
 }
 for(int i=0;i<4;i++)gear.grips[i]=hsub(hr(m+idx[6+i],3),off);
 gear.neck=hsub(hr(m+idx[10],3),off);gear.sc=sc;
 gear.top=id;gear.valid=1;gear.topTime=now;gear.body=hcommon(&hz.legs,&hz.chest);
}
static uintptr_t hDraw(Byte *drawable,Matrix *initial,Byte *dest,unsigned n,unsigned char history,Matrix **prev,Matrix **curr){
 uintptr_t status=hDrawCore(drawable,initial,dest,n,history,prev,curr);
 if(!hasHarness||n<78||n>1024||!curr||!*curr||!prev)return status;
 Byte *item=hptr(drawable,8);
 if(!item)return status;
 HId own=hid(item);
 if(!own||hinstance(own)!=item)return status;
 double now=htime();
 AcquireSRWLockShared(&hLock);
 int group=familyIndex(altLeg),legId=altLeg?altLeg->model:0;
 HId parent=hz.legs.n>1?hz.legs.path[1]:0;
 int matchLeg=hz.legs.n&&own==hz.legs.path[0];
 int matchTop=!group&&hz.chest.n&&own==hz.chest.path[0];
 ReleaseSRWLockShared(&hLock);
 if(!matchLeg&&!matchTop&&(!group||!parent||own==parent||n<146||!hcontainsPath(item,parent,now)))return status;
 Byte *obj=hptr(item,0x80);if(!obj)return status;
 unsigned count=hCount(obj);if(count>n)count=n;
 const NativeMap *nm=nativeLayout(count,!matchLeg,group,legId);
 const OutfitSwitch *layout=nm?layouts+nm->index:layoutFor(count,!matchLeg,group);
 if(!layout)return status;
 AcquireSRWLockExclusive(&hLock);
 if(group!=familyIndex(altLeg)||(matchLeg&&own!=hz.legs.path[0])||
   (matchTop&&own!=hz.chest.path[0])||(group&&(hz.legs.n<2||hz.legs.path[1]!=parent))){
  ReleaseSRWLockExclusive(&hLock);return status;
 }
 if(!matchLeg&&group){
  alternateGear(layout,*curr,own,now,*curr==hScratch.now);
  if(gear.top!=own||gear.topTime!=now){ReleaseSRWLockExclusive(&hLock);return status;}
 }
 HV shifted=(*curr==hScratch.now&&hActive)?hz.current.delta:hv(0,0,0);
 int show=!hideKit;
 if(show)strapOn++;else strapOff++;
 ReleaseSRWLockExclusive(&hLock);
 LONG selected=slotMask;
 Matrix *previous=*prev,*current=*curr;
 if(nm){
  if(current!=hScratch.now)memcpy(hScratch.now,current,count*sizeof(Matrix));
  int historyOk=previous&&previous!=current;
  if(historyOk&&previous!=hScratch.prev)memcpy(hScratch.prev,previous,count*sizeof(Matrix));
  nativePose(nm,own,hScratch.now,historyOk?hScratch.prev:NULL,now,shifted);
  restoreStraps(hScratch.now,hScratch.now,count,&nm->layout,show);
  if(hasSlots)accessoryPose(hScratch.now,count,layout,selected);
  *curr=hScratch.now;
  if(previous==current)*prev=*curr;
  else if(historyOk){
   restoreStraps(hScratch.prev,hScratch.prev,count,&nm->layout,show);
   if(hasSlots)accessoryPose(hScratch.prev,count,layout,selected);
   *prev=hScratch.prev;
  }
  return status;
 }
 restoreStraps(hScratch.now,current,count,layout,show);
 if(hasSlots)accessoryPose(hScratch.now,count,layout,selected);
 *curr=hScratch.now;
 if(previous==current)*prev=*curr;
 else if(previous){restoreStraps(hScratch.prev,previous,count,layout,show);if(hasSlots)accessoryPose(hScratch.prev,count,layout,selected);*prev=hScratch.prev;}
 return status;
}
