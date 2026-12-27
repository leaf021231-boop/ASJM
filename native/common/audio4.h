#include "footbank.h"

#include "detect.h"
typedef struct {unsigned m,a,l,take;float gain;double at;} FNote;
static SRWLOCK fsLock=SRWLOCK_INIT;
static HANDLE fsSignal;
static volatile LONG fsReady,fsPlayed,fsLost,fsLevel=1,fsBound=1;
static struct {
 Detect4 q; HId root; unsigned seed,w,r,queued,variant[FS_MATERIALS][FS_ACTIONS][2][2],lands,takeoffs,turns,why[4],unknown,mat;
 unsigned stopMask[FS_MATERIALS][3];
 FNote queue[16];
} fs;
#ifdef H2_TEST
static void fsPrepare(void){}
#else
#include "footoutput.h"
#endif
static int material4(unsigned tag){
 switch(tag){
  case 55571525u:return 1; /* Stone */
  case 2031291971u:return 2; /* Metal */
  case 87955803u:return 3; /* Hard wood */
  case 1997781802u:return 5; /* Snow steps, DryGrass stops and falls */
  case 2903819168u:return FS_GrittyStone;
  case 2448396708u:return FS_WetStone;
  case 2633135883u:return FS_ThinMetal;
  case 3693845013u:return FS_BellMetal;
  case 2725007957u:return FS_HollowWood;
  case 3741997081u:return FS_CreakyWood;
  case 4285782231u: /* Bones */
  case 224245420u: /* Flesh */
  case 1720592732u:return FS_Mud;
  case 3625833213u:return FS_Dirt;
  case 2156740572u:return FS_Sand;
  case 582122640u:return FS_Grass;
  case 938052914u:return FS_DryGrass;
  case 697077622u:return FS_ShallowWater;
  case 2469681972u:return FS_DeepWater;
  case 4254736702u:return FS_Puddle;
  case 2872255031u:return FS_Carpet;
  case 3222885922u:return FS_Glass;
  default:return 0;
 }
}
static unsigned event20[FS_ACTIONS];
static double stepsAfter20;

static int currentMaterial20(void){
 uint64_t packed=InterlockedCompareExchange64(&floor4,0,0);
 return material4(GetTickCount()-(unsigned)(packed>>32)<700?(unsigned)packed:0);
}
static void cue20(int gait,int k,double now){
 if(gait<=0||gait>=FS_ACTIONS||(unsigned)k>1)return;
 if(now<quietUntil7||!fsEnabled)return;
 if(gait<4&&now<stepsAfter20)return;
 if(gait<PLANT20&&jump5.last>0&&now<jump5.last+(gait==4?.09:.13))return;
 jump5.last=now;
 int mat=currentMaterial20();

 if(!mat){mat=1;fs.unknown++;}
 fs.mat=mat;
 if(dbRequest< -12||dbRequest>12)return;
 unsigned x=fs.seed?fs.seed:1234567u;x^=x<<13;x^=x>>17;x^=x<<5;fs.seed=x;
 unsigned variants=fsCounts[mat][gait][k];if(!variants)return;
 /* Expanded gaits have two stems per foot, each with A/B/C takes.
    Shared fallback recordings share their previous-take history. */
 unsigned base=variants==6?(x&1u):0, n=variants==6?3:variants;
 /* Aliases share take history with their generated substitutes. */
 unsigned bank=mat;
 if(gait<6)bank=mat==1?FS_GrittyStone:mat==2?FS_ThinMetal:mat==3?FS_HollowWood:mat==5?FS_DryGrass:mat;
 else if(mat==5)bank=FS_DryGrass;
 unsigned pool=gait;
 unsigned *last=&fs.variant[bank][pool][gait>=4?0:k][base];
 unsigned pick=(x>>1)%n;
 if(n==9&&gait>=PLANT20&&gait<=PIVOT20){
  unsigned *mask=&fs.stopMask[bank][gait-PLANT20],available=*mask;
  if(!available){
   *mask=available=511;
   if(*last)available&=~(1u<<(*last-1));
  }
  unsigned count=0;
  for(unsigned bits=available;bits;bits&=bits-1)count++;
  unsigned ordinal=x%count;
  for(pick=0;pick<9;pick++)if((available&(1u<<pick))&&ordinal--==0)break;
  *mask&=~(1u<<pick);
 }else if(n>1&&*last==pick+1)pick=(pick+1+x/64%(n-1))%n;
 *last=pick+1;pick+=3*base;
 /* 0 dB = -15.5 dBFS peak. At maximum, each sample retains headroom. */
 double vol=pow(10.,(dbRequest-12)/20.)*(gait==1?.86:1.);
 FNote note={mat,gait,k,pick,(float)vol,now};
 AcquireSRWLockExclusive(&fsLock);
 if(fs.w-fs.r<16){fs.queue[fs.w++&15]=note;fs.queued++;event20[gait]++;if(fsSignal)SetEvent(fsSignal);}
 else InterlockedIncrement(&fsLost);
 ReleaseSRWLockExclusive(&fsLock);
}

static void sound5(int gait,int k,double now){cue20(gait,k,now);}
#include "stop20.h"
typedef struct {double high,low,prev;int armed;} Foot5;
static struct {HId owner;Foot5 foot[2];double time;} pivot5;
static void extra5(const Matrix *m,int id,int mode,double now){
 if(!hz.root||!hEnabled||now<hz.blocked||!fsEnabled||!m)return;
 if(hz.root!=jump5.owner)jump5=(typeof(jump5)){.owner=hz.root};
 if(airborne5(id)||landed5(id))notice5(id,1,now);
 if(mode!=0&&mode!=11&&mode!=12&&mode!=1&&mode!=2){
  jump5.armed=0;pivot5.time=0;return;
 }
 if(mode==2)return;
 double unit=hlen(hr(m+5,0))*.1;if(!(unit>.0001&&unit<1))return;
 double h[2],z=hr(m,3).z;
 for(int k=0;k<2;k++){
  const Matrix *a=m+(k?37:8);
  h[k]=fmin((hr(a,3).z-z)/unit-65,(hr(a+1,3).z-z)/unit-22);
  if(!isfinite(h[k])||fabs(h[k])>1200){pivot5.time=0;return;}
 }
 int side=h[1]<h[0];
 stop20(id,mode,now,h[side],side);
 if(jump5.armed){
  double age=now-jump5.take;
  /* Ground launch clips only. Air loops and dropping off ledges stay silent. */
  if(!jump5.launched&&age>=0&&age<.12&&
     (id==14904||id==14977||id==14978||id==14980||id==14998||id==15172)){
   jump5.launched=1;unsigned before=fs.queued;sound5(5,side,now);
   if(fs.queued!=before)fs.takeoffs++;
  }
  int land=jump5.ground>jump5.take&&now-jump5.ground<.18;
  int onFoot=mode!=11&&!airborne5(id)&&now-jump5.air>.035&&h[side]<30;
  if(now-jump5.air>.40||age>4||age<0)jump5.armed=0;
  else if(age>.095&&((land&&h[side]<55)||onFoot)){
   jump5.armed=0;jump5.lock=now+.235;fs.q=(Detect4){0};fs.lands++;
   sound5(4,side,now);pivot5.time=0;return;
  }
 }
 if(mode==11||jump5.armed||now<jump5.lock||(!turnClip5(id)&&now-jump5.turn>.07)){
  pivot5.time=0;return;
 }
 double dt=now-pivot5.time;
 if(pivot5.owner!=hz.root||!pivot5.time||dt<=0||dt>.09){
  pivot5.owner=hz.root;pivot5.time=now;
  for(int k=0;k<2;k++)pivot5.foot[k]=(Foot5){h[k],h[k],h[k],h[k]>26};
  return;
 }
 if(dt<.002)return;
 pivot5.time=now;
 for(int k=0;k<2;k++){
  Foot5 *f=pivot5.foot+k;double v=(h[k]-f->prev)/dt;f->prev=h[k];
  f->low=fmin(f->low,h[k]);f->high=fmax(f->high,h[k]);
  if(h[k]>12&&h[k]-f->low>18)f->armed=1;
  if(f->armed&&h[k]<=11&&f->high-h[k]>11&&v< -35){
   f->armed=0;f->low=f->high=h[k];
   if(now-jump5.last>.165){sound5(1,k,now);fs.turns++;}
  }
 }
}
static void audio4(const Matrix *m,int id,int mode,double now){
 int gait=riskGait(id); if(turnClip5(id)||jump5.turn>0&&now-jump5.turn<.07||now<jump5.lock||jump5.armed){fs.q=(Detect4){0};return;}
 if(!hEnabled||!hz.root||hz.current.id<=0||(mode&&mode!=12)||now<hz.blocked||
    gait<1||gait>3||!fsEnabled){fs.q=(Detect4){0};return;}
 if(fs.root!=hz.root){fs.root=hz.root;fs.q=(Detect4){0};}
 double unit=hlen(hr(m+5,0))*.1;
 if(!(unit>.0001&&unit<1)){fs.q=(Detect4){0};return;}
 double z=hr(m,3).z,h[2];
 for(int i=0;i<2;i++){
  const Matrix *a=m+(i?37:8);
  h[i]=fmin((hr(a,3).z-z)/unit-65,(hr(a+1,3).z-z)/unit-22);
 }
 int k=impact4(&fs.q,h[0],h[1],now,gait);
 if(k<0)return;
 fs.why[fs.q.reason]++;
 sound5(gait,k,now);
}
