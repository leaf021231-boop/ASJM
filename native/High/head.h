/* Tactical head object only. Six transforms shared with the stock strand solver.
   Never add an offset to an already translated input, including during a pause. */
static const unsigned char hScalp[6]={9,12,13,14,15,16};
typedef struct {HId owner; Matrix *key;HV before[6],after[6];} HHeadCopy;
static struct {
 HHeadCopy sample[6]; unsigned cursor;
 unsigned long long found,published,matched,guard,restored,probes;
 HId owner; double dy;
} hair;
static int hHairOn=1;
static volatile LONG hHadHead;
static int hHeadMatch(Cloth *c){
 if(!c||c->n!=1||!c->owner||!c->def||c->def->n!=1||!c->def->strips)return 0;
 Strip *s=c->def->strips;
 if(!s->m||s->id!=10497||s->parent!=82||s->n!=4||s->ns!=5)return 0;
 for(int j=0;j<4;j++){
  Mass *m=s->m+j;
  if(m->bone!=83+j||m->count!=(j<2)||fabs(m->rest[2]-154.46)>.02)return 0;
  if(j<2&&(!m->anchors||m->anchors[0].bone!=9))return 0;
 }
 return 1;
}
static int hNear3(HV a,HV b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static HHeadCopy *hHeadFind(HId owner,Matrix *src,int copied,int v){
 if(!owner||!src||owner!=hair.owner)return NULL;
 for(int j=0;j<HCOUNT(hair.sample);j++){
  HHeadCopy *z=hair.sample+(hair.cursor+HCOUNT(hair.sample)-1-j)%HCOUNT(hair.sample);
  if(z->owner!=owner||(!copied&&z->key!=src))continue;
  if(hNear3(hr(src+hScalp[v],3),z->after[v]))return z;
 }
 return NULL;
}
static void hHeadPose(Cloth *c,int after){
 if(!hInstalled||!hHeadMatch(c))return;
 Byte *pose=hptr(c->owner,0xe0);
 Matrix *bones=pose?*(Matrix**)(pose+0x70):NULL;
 if(!bones)return;
 HId owner=hid(c->owner);
 if(!owner||hinstance(owner)!=c->owner)return;
 AcquireSRWLockExclusive(&hLock);
 int undone=0;
 for(int v=0;v<6;v++){
  HHeadCopy *prev=hHeadFind(owner,bones,0,v);
  if(prev){hset(bones+hScalp[v],3,prev->before[v]);undone=1;}
 }
 hair.restored+=undone;
 if(!after)goto done;
 hair.probes++;
 if(!hActive||!hHairOn||!hEnabled||!hz.root||!hz.current.id||htime()<hz.blocked)goto done;
 HOwner path=hpath(c->owner,htime());
 if(!hcontains(&path,hz.root)||owner==hz.root||owner==hz.chest.path[0]||owner==hz.legs.path[0])goto done;
 hair.found++;hair.owner=owner;InterlockedExchange(&hHadHead,1);
 double sc=hlen(hr(bones+9,0));
 double head=hlen(hsub(hr(bones+9,3),hr(bones+8,3)))/sc;
 double tie=hlen(hsub(hr(bones+12,3),hr(bones+9,3)))/sc;
 if(!(sc>.0001&&sc<10&&head>3.1&&head<6.0&&tie>7&&tie<16&&hlen(hz.current.delta)<12.6*sc)){
  hair.guard++;goto done;
 }
 for(int j=0;j<6;j++){
  Matrix *m=bones+hScalp[j];
  if(!(fabs(hlen(hr(m,0))/sc-1)<.05&&hlen(hsub(hr(m,3),hr(bones+9,3)))<42*sc)){
   hair.guard++;goto done;
  }
 }
 HHeadCopy *z=hair.sample+hair.cursor;hair.cursor=(hair.cursor+1)%HCOUNT(hair.sample);
 z->owner=owner;z->key=bones;
 for(int v=0;v<6;v++){
  Matrix *m=bones+hScalp[v];
  z->before[v]=hr(m,3);
  hset(m,3,hadd(z->before[v],hz.current.delta));
  z->after[v]=hr(m,3);
 }
 hair.dy=hlen(hz.current.delta)*10/sc;hair.published++;
done:
 ReleaseSRWLockExclusive(&hLock);
}
/* Face skinning may receive either the original array or a game-owned copy.
   Always use its original values plus the current display translation exactly once. */
static void hHeadDisplay(HId owner,Matrix *out,Matrix *in,unsigned n,const HChange *change){
 if(n<17||!in)return;
 AcquireSRWLockExclusive(&hLock);
 int hit=0;
 for(int v=0;v<6;v++){
  HHeadCopy *z=hHeadFind(owner,in,1,v);
  if(z){hset(out+hScalp[v],3,hadd(z->before[v],change->delta));hit=1;}
 }
 hair.matched+=hit;
 ReleaseSRWLockExclusive(&hLock);
}
