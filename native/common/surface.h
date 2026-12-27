/* Mirror successful surface switches only. */
static volatile LONG lastMat,lastShoe,mats;
static volatile LONG64 floor4,shoeEmitter,playerSurface7;
/* The material can precede the shoe switch. Keep recent surfaces per object;
   the game can emit unrelated NPC steps between two player contacts. */
static SRWLOCK surfaceLock16=SRWLOCK_INIT;
static struct {uint64_t object,packed;} recent16[8];
static unsigned cursor16;
static void terrainEvent16(unsigned g,unsigned v,uint64_t id,unsigned tick){
 AcquireSRWLockExclusive(&surfaceLock16);
 if(g==3927879628u){
  uint64_t token=((uint64_t)tick<<32)|v;
  int player=id&&id!=UINT64_MAX&&id==(uint64_t)InterlockedCompareExchange64(&shoeEmitter,0,0);
  if(player)InterlockedExchange64(&playerSurface7,token);
  if(id&&id!=UINT64_MAX&&v&&v!=1983098473u){
   unsigned i=0;while(i<8&&recent16[i].object!=id)i++;
   if(i==8)i=cursor16++&7;
   recent16[i].object=id;recent16[i].packed=token;
   if(player)InterlockedExchange64(&floor4,token);
  }
  InterlockedExchange(&lastMat,v);InterlockedIncrement(&mats);
 }else if(g==1236250929u){
  if((uint64_t)InterlockedExchange64(&shoeEmitter,id)!=id){
   InterlockedExchange64(&playerSurface7,0);
   uint64_t prior=0;
   for(int i=0;i<8;i++)if(id&&recent16[i].object==id&&(unsigned)(tick-(unsigned)(recent16[i].packed>>32))<700)prior=recent16[i].packed;
   InterlockedExchange64(&floor4,prior);
  }
  InterlockedExchange(&lastShoe,v);
 }
 ReleaseSRWLockExclusive(&surfaceLock16);
}
#ifndef H2_TEST
typedef unsigned (*FSSet)(unsigned,unsigned,uint64_t);
static FSSet fsSetReal;
static unsigned fsSetEvent(unsigned g,unsigned v,uint64_t id){
 unsigned rc=fsSetReal(g,v,id);
 if(rc==1&&(g==3927879628u||g==1236250929u)) terrainEvent16(g,v,id,GetTickCount());
 return rc;
}
static int observeSurface(HMODULE game){
 fsSetReal=(FSSet)(void*)GetProcAddress(game,"?SetSwitch@SoundEngine@AK@@YA?AW4AKRESULT@@KK_K@Z");
 if(!fsSetReal||DetourTransactionBegin()!=0)return 0;
 if(DetourAttach((PVOID*)&fsSetReal,(PVOID)fsSetEvent)!=0){DetourTransactionAbort();return 0;}
 return DetourTransactionCommit()==0;
}
#endif
