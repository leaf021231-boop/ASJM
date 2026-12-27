/* Tactical only. The draw receives a transient matrix palette. Do not
   modify the animation pose, inventory, collision, or game-owned history. */
static volatile LONG hideKit=1;
typedef struct {
 HId id,root;
 double seen,handUntil;
 HV local[6];
 int hidden,hand;
} GSlot;
static struct {
 HId body,top,low,head;
 double topTime,lowTime,sc;
 Matrix anchor[6];
 HV grips[4],neck;
 int valid;
 unsigned long long hide,hand,bow,skip,rigid,skinned;
 GSlot cache[64];
} gear;
static void gearPose(int lower,Matrix *m,int ready,double now){
 if(lower){gear.lowTime=ready?now:0;gear.low=hz.legs.path[0];}
 else{
  gear.valid=0;gear.topTime=ready?now:0;gear.top=hz.chest.path[0];
  if(ready&&m){
   double sc=hlen(hr(m+6,0)); // 1 scene unit is 10 mm at native scale.
   if(sc>.0001&&sc<10){
    int rows[]={105,4,6,7,106,110},hands[]={12,54,18,60};
    for(int k=0;k<6;k++)gear.anchor[k]=m[rows[k]];
    for(int k=0;k<4;k++)gear.grips[k]=hr(m+hands[k],3);
    gear.neck=hr(m+8,3);gear.sc=sc;
    double spine=hlen(hsub(hr(m+7,3),hr(m+105,3)))/sc;
    double span=hlen(hsub(hr(m+106,3),hr(m+110,3)))/sc;
    gear.valid=spine>18&&spine<55&&span>6&&span<28;
   }
  }
 }
 gear.body=hcommon(&hz.legs,&hz.chest);
}
static int gearBow(const HOwner *path,double now){
 int match=0;
 for(int j=0;j<path->n;j++){
  Byte *obj=hinstance(path->path[j]);
  if(!obj||!(viewMask&viewBit(obj)))continue;
  AcquireSRWLockShared(&viewLock);
  for(int i=0;i<8;i++)if(views[i].key==obj&&now-views[i].seen<.8){match=1;break;}
  ReleaseSRWLockShared(&viewLock);
  if(match)break;
 }
 return match;
}
static void gearShrink(Matrix *dst,const Matrix *src,HV pos){
 *dst=*src;
 for(int i=0;i<3;i++)hset(dst,i,hmul(hr(src,i),.000001));
 hset(dst,3,pos);
}
static int gearDraw(Byte *obj,Byte *dest,unsigned n,Matrix **old,Matrix **cur){
 // The gameplay guns use 6-13 transforms, quivers and bottles 5, rope 9,
 // knives up to 25. The smallest tracked gameplay bow has 17 after markers.
 if(!hideKit||!obj||!dest||!cur||!old||(n>13&&n!=25))return 0;
 HId who=hid(obj);
 if(!who||hinstance(who)!=obj)return 0;
 double now=htime();
 AcquireSRWLockShared(&hLock);
 HId root=gear.body;
 int watch=root&&gear.valid&&who!=root&&who!=gear.top&&who!=gear.low&&who!=hair.owner&&
  now-gear.topTime<.17&&now-gear.lowTime<.17&&now>=hz.blocked;
 ReleaseSRWLockShared(&hLock);
 if(!watch)return 0;
 HOwner path=hpath(obj,now);
 if(!hcontains(&path,root))return 0;
 if(gearBow(&path,now)){
  AcquireSRWLockExclusive(&hLock);gear.bow++;ReleaseSRWLockExclusive(&hLock);return 0;
 }
 Byte *native=hptr(dest,8);if(!native)return 0;
 Matrix original;memcpy(&original,native+0x50,sizeof(original));
 unsigned count=n;
 if(n>1){
  Byte *model=hptr(obj,0x80);if(!model||!*cur)return 0;
  unsigned actual=hCount(model);if(actual<count)count=actual;
  if(count<2)return 0;
 }
 HV xyz=hr(&original,3);
 AcquireSRWLockExclusive(&hLock);
 if(!gear.valid||root!=gear.body||hcontains(&path,hair.owner)||hcontains(&hz.chest,who)||hcontains(&hz.legs,who)){
  ReleaseSRWLockExclusive(&hLock);return 0;
 }
 double sc=gear.sc;
 HV hip=hr(gear.anchor,3);
 if(!(hlen(hsub(xyz,hip))<sc*85)){gear.skip++;ReleaseSRWLockExclusive(&hLock);return 0;}
 GSlot *slot=gear.cache;
 for(int j=0;j<64;j++){
  GSlot *s=gear.cache+j;
  if(s->id==who){slot=s;break;}
  if(s->seen<slot->seen)slot=s;
 }
 if(slot->root!=root||slot->id!=who||now-slot->seen>.22)*slot=(GSlot){.id=who,.root=root};
 double closest=999,stable=999,hand=999;
 for(int k=0;k<6;k++){
  const Matrix *b=gear.anchor+k;
  HV v=hsub(xyz,hr(b,3));
  HV local=hv(hdot(v,hr(b,0)),hdot(v,hr(b,1)),hdot(v,hr(b,2)));
  local=hmul(local,1./(sc*sc));
  double d=hlen(v)/sc;
  if(d<closest)closest=d;
  if(d<42&&slot->seen)stable=fmin(stable,hlen(hsub(local,slot->local[k])));
  slot->local[k]=local;
 }
 // Prefer the grip or wrist when an item is moving off a stow socket.
 // A hand passing over an already fixed belt should not reveal the belt.
 for(int k=0;k<4;k++){
  hand=fmin(hand,hlen(hsub(xyz,gear.grips[k]))/sc);
  if(count>1)hand=fmin(hand,hlen(hsub(hr(*cur+1,3),gear.grips[k]))/sc);
 }
 int attached=slot->hidden&&stable<.70;
 int inHand=(hand<14.5&&!attached)||hand<3.5;
 if(inHand)slot->handUntil=now+.105;
 int keep=inHand||now<slot->handUntil;
 for(int j=1;j<path.n&&path.path[j]!=root;j++){
  for(int i=0;i<64;i++){
   GSlot *s=gear.cache+i;
   if(s->root!=root||s->id!=path.path[j]||now-s->seen>.08)continue;
   if(s->hand)keep=1;
   else if(s->hidden&&hand>=14.5)closest=0;
  }
 }
 int worn=closest<36.5||(slot->hidden&&closest<40);
 int hide=!keep&&worn&&hlen(hsub(xyz,gear.neck))>sc*9;
 slot->seen=now;slot->hand=keep;slot->hidden=hide;
 if(hide){gear.hide++;if(n<=1)gear.rigid++;else gear.skinned++;}
 else if(keep)gear.hand++;else gear.skip++;
 if(hActive&&hz.root==root)hip=hadd(hip,hz.current.delta);
 ReleaseSRWLockExclusive(&hLock);
 if(!hide)return 0;
 // Co-locate both history palettes inside the pelvis. Keep a tiny nonzero
 // basis for the normal transform, and leave the upstream arrays untouched.
 if(count>1){
  for(unsigned k=0;k<count;k++)gearShrink(hScratch.now+k,*cur+k,hip);
  *cur=hScratch.now;
  if(*old)*old=hScratch.now;
 }
 _Alignas(16) Matrix copy;gearShrink(&copy,&original,hip);
 hNowRoot(dest,&copy,0,1);hPrevRoot(dest,&copy,0,1);
 return 1;
}
