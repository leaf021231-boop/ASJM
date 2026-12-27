/* hLock serializes traversal state. No sound work on the graph callback. */
static struct {
 HId owner;int clip;double phase,at,last;unsigned mask,started;
} wall22;
static struct {unsigned played[4],unknown,seen,seed,lastTake[4];int clip,material;} wallStats22;
static int wallMaterial22(unsigned now){
 uint64_t surface=InterlockedCompareExchange64(&floor4,0,0);
 unsigned age=now-(unsigned)(surface>>32);
 /* Require a recent surface from the player's emitter during this climb.
    Allow a small lead for a surface event preceding the first pose. */
 if(!surface||age>=700||age>now-wall22.started+80u)return 0;
 return material4((unsigned)surface);
}
static void wallSound22(unsigned kind,double now){
 if(now<quietUntil7||!fsEnabled||dbRequest< -12||dbRequest>12||!hEnabled||
    now<hz.blocked||!hz.root||wall22.owner!=hz.root||kind<6||kind>8)return;
 if(wall22.last&&now-wall22.last<.112)return;
 int mat=wallMaterial22(GetTickCount());
 if(kind==WALL_SLIP22&&(mat==3||mat==FS_HollowWood||mat==FS_CreakyWood))kind=WOOD_SLIP22;
 unsigned key=kind-6,x=wallStats22.seed?wallStats22.seed:423257u;
 x^=x<<13;x^=x>>17;x^=x<<5;wallStats22.seed=x;
 unsigned take=x%4;
 if(wallStats22.lastTake[key]==take+1)take=(take+1+((x>>8)%3))%4;
 double gain=pow(10.,(dbRequest-12)/20.);
 FNote note={FS_WALL22,kind,0,take,(float)gain,now};
 AcquireSRWLockExclusive(&fsLock);
 if(fs.w-fs.r<16){
  fs.queue[fs.w++&15]=note;fs.queued++;wall22.last=now;
  wallStats22.played[key]++;wallStats22.lastTake[key]=take+1;
  wallStats22.material=mat;wallStats22.clip=wall22.clip;wallStats22.unknown+=!mat;
  if(fsSignal)SetEvent(fsSignal);
 }else InterlockedIncrement(&fsLost);
 ReleaseSRWLockExclusive(&fsLock);
}
static int wallTick22(int id,int mode,double now){
 WallInput22 input=wallInput22;wallInput22=(WallInput22){0};
 const WallTrack22 *t=input.track;
 if(!t||id!=t->id||!hz.root||input.owner!=hz.root||!(mode==5||mode==6||mode==11)||
    now<hz.blocked||!hEnabled||now+.00001<input.time||now-input.time>.10||hz.weight<.15)return 0;
 wallStats22.seen++;
 unsigned stamp=GetTickCount();
 if(hz.root!=wall22.owner||now<wall22.at||now-wall22.at>.18)
  wall22=(typeof(wall22)){.owner=hz.root,.started=stamp};
 double phase=input.phase,dt=now-wall22.at,unit=t->step/2500.;
 int fresh=wall22.clip!=id;
 int loop=!fresh&&t->loop&&wall22.phase>.72*t->n&&phase<.28*t->n;
 if(fresh||loop){wall22.mask=0;wall22.clip=id;}
 double prior=fresh?phase-.085/unit:wall22.phase-(loop?t->n:0);
 if(!fresh&&(phase-prior)*unit>dt*2+.065)prior=phase-.045/unit;
 if(!fresh&&!loop&&phase<prior)prior=phase;
 wall22.at=now;wall22.phase=phase;
 /* Cross each mark once. Pose holds, rewinds and skipped frames never
    replay a backlog. A genuine loop rearms the next set of contacts. */
 for(int j=0;j<t->count;j++){
  WallMark22 m=t->mark[j];
  if(m.frame>phase||(wall22.mask&(1u<<j)))continue;
  wall22.mask|=1u<<j;
  if(m.frame>prior&&(phase-m.frame)*unit<=.085)wallSound22(m.kind,now);
 }
 jump5.armed=0;pivot5.time=0;fs.q=(Detect4){0};
 return 1;
}
