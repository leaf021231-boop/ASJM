/* Renderer observes the exact registered cloth owner. No pointers are
   followed after publication. A continuously submitted hidden bow stays
   locked out after a confirmed gun until a fresh bow transition. */
static SRWLOCK viewLock=SRWLOCK_INIT;
typedef struct {const void *key;double seen,draw,prev,gunSince,awaySince;int blocked,missing,streak;} BowView;
static BowView views[8];
static volatile LONG64 viewMask;
static LONG64 viewBit(const void *key){return (LONG64)(1ULL<<(((uintptr_t)key>>5)&63));}
static int bowStrict=1,viewRecent,viewLocked;
static unsigned long long viewCount,viewDenied;
static BowView *viewFor(const void *key){
 BowView *old=views;
 for(int i=0;i<8;i++){
  if(views[i].key==key)return views+i;
  if(views[i].seen<old->seen)old=views+i;
 }
 *old=(BowView){.key=key};return old;
}
static void viewTrack(const void *key,double now){
 if(!(viewMask&viewBit(key)))InterlockedOr64(&viewMask,viewBit(key));
 AcquireSRWLockExclusive(&viewLock);
 BowView *v=viewFor(key);
 if(now-v->seen>.8){v->missing=1;v->draw=v->prev=0;v->streak=0;v->gunSince=v->awaySince=0;}
 v->seen=now;
 ReleaseSRWLockExclusive(&viewLock);
}
static void viewSubmit(const void *key,double now){
 if(!key||!(viewMask&viewBit(key)))return;
 AcquireSRWLockExclusive(&viewLock);
 for(int i=0;i<8;i++){
  BowView *v=views+i;
  if(v->key!=key||now-v->seen>.3)continue;
  if(now-v->draw>.0008){
   v->prev=v->draw;v->draw=now;v->streak=now-v->prev>.095?1:(v->streak<10?v->streak+1:10);
   viewCount++;
  }break;
 }
 ReleaseSRWLockExclusive(&viewLock);
}
static int viewPhase(const void *key,double now,int state,int gun,double err){
 if(!key)return state;
 AcquireSRWLockExclusive(&viewLock);
 BowView *v=viewFor(key);
 int fresh=v->streak>=2&&now-v->draw<=.075&&now+.004>=v->draw;
 if(!fresh&&v->draw>0&&now-v->draw>.095)v->missing=1;
 if(gun){
  if(!v->gunSince)v->gunSince=now;
  if(now-v->gunSince>.09&&err<.17){v->blocked=1;v->awaySince=0;}
 }else{
  v->gunSince=0;
  if(fresh&&state==2){
   if(!v->awaySince)v->awaySince=now;
   if(now-v->awaySince>.055)v->blocked=0;
  }else v->awaySince=0;
  if(fresh&&v->missing&&v->streak>=3){v->blocked=0;v->missing=0;}
 }
 viewRecent=fresh;viewLocked=v->blocked;
 if(state==3){
  if(gun)state=5;
  else if(bowStrict&&(!fresh||v->blocked)){state=v->blocked?7:6;viewDenied++;}
 }
 ReleaseSRWLockExclusive(&viewLock);
 return state;
}
