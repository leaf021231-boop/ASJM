/* ASJM 0.5D. Track the free string before fitting the stowed route. */
typedef struct {int parent,tag,count,springs,first;} Ribbon;
typedef struct {const char *name;int sid,n,ix[8]; Ribbon r[20];} BowProfile;
static const BowProfile profiles[]={
#include "profiles.inc"
};
typedef struct {int side;float rest[3];unsigned char motion[3],ix[4],weight[4];} Sample;
static const Sample skin[]={
#include "samples.inc"
};
typedef struct {const BowProfile *rig; const void *key;double t,p[8][3];} Route;
static Route routes[6];
static long long bowFrames,bowCalls,touches;
static double lastBowTime,lastContactTime,depthNow,depthMax,minGap=9999,trace[8][3],handleZ;
static int tracking,detailBody;
static const char *bowName="none";
static int bowOn=1,bowWidth=10,bowBias=0,bowRelease=65;
#include "wraps.inc"
#include "tension.inc"
static const BowProfile *bow_id(const Def *d,int count){
 if(!d||d->n!=count||!d->strips)return NULL;
 for(size_t i=0;i<sizeof(profiles)/sizeof(*profiles);i++){
  const BowProfile *p=profiles+i;
  if(count!=p->n||d->strips->id!=p->r->tag)continue;
  int j=0;
  for(;j<count;j++){
   const Strip *s=d->strips+j;const Ribbon *r=p->r+j;
   if(s->id!=r->tag||s->parent!=r->parent||s->n!=r->count||s->ns!=r->springs||
       !s->m||s->m->bone!=r->first)break;
  }
  if(j==count)return p;
 }
 return NULL;
}
static void capture(const BowProfile *p,const void *key,Matrix *m,double now){
 bowCalls++;
 if(!m)return;
 int slot=0;Route z={0};
 for(int j=0;j<6;j++){
  if(routes[j].key==key){slot=j;break;}
  if(routes[j].t<routes[slot].t)slot=j;
 }
 for(int j=0;j<8;j++)for(int k=0;k<3;k++){
  z.p[j][k]=m[p->ix[j]].row[3][k];
  if(!isfinite(z.p[j][k]))return;
 }
 z.rig=p;z.t=now;z.key=key;routes[slot]=z;bowFrames++;lastBowTime=now;
 apply_route(routes+slot,m,now);
}
static double dist3(const double *a,const double *b){
 double v[3];for(int j=0;j<3;j++)v[j]=a[j]-b[j];return norm3(v);
}
static int local_route(double now,const double *pose,double scale){
 double best=1e15;int phase=0;bowName="none";handleZ=0;selected=NULL;
 for(int i=0;i<6;i++){
  Route *r=routes+i;
  if(!r->rig||now-r->t>.075||now<r->t)continue;
  double line[8][3];
  for(int k=0;k<8;k++){
   double diff[3];
   for(int a=0;a<3;a++)diff[a]=(r->p[k][a]-pose[9+a])*10/scale;
   for(int a=0;a<3;a++)line[k][a]=d3(diff,pose+a*3);
  }
  double span=dist3(line[0],line[6]),handle=norm3(line[7]);
  int sane=span>450&&span<1900&&handle<580&&norm3(line[3])<750;
  for(int a=1;a<=6;a++)if(dist3(line[a],line[a-1])>900)sane=0;
  /* A stowed grip must be behind the chest, with the string routed forwards. */
  int back=sane&&line[7][2]<-12&&line[3][2]-line[7][2]>55&&
           fabs(line[7][0])<340&&fabs(line[7][1])<390;
  double score=handle+(back?0:sane?2000:4000);
  if(score>=best)continue;
  best=score;phase=back?3:sane?2:1;selected=r;
  memcpy(trace,line,sizeof(line));bowName=r->rig->name;handleZ=line[7][2];
 }
 return phase;
}
/* One-sided, prescribed contact with finite segments. The closest strip wins at joints. */
static double squeeze(const double *s){
 double maxDepth=0;
 for(int j=0;j<6;j++){
  double *a=trace[j],*b=trace[j+1],u=b[0]-a[0],v=b[1]-a[1],den=u*u+v*v;
  if(den<.01)continue;
  double x=s[0]-a[0],y=s[1]-a[1],t=fmax(0,fmin(1,(x*u+y*v)/den));
  double dx=x-t*u,dy=y-t*v,d2=dx*dx+dy*dy;
  if(d2>3600)continue;
  double d=sqrt(d2),z=a[2]+t*(b[2]-a[2]);
  double gap=z-s[2]-clearance-bowBias;
  if(d<12&&gap<minGap)minGap=gap;
  if(gap>=0||z<10||gap< -152||d>4*bowWidth+2)continue;
  double wrap=wrapping(j,t);
  double radial=fmax(0,d-1.45-2.65*wrap);
  double core=radial/((.27+.068*wrap)*bowWidth);
  double amp=fmin(depthCap,-gap)*(.76*exp(-.5*core*core)+.24*exp(-radial/bowWidth));
  if(amp>maxDepth)maxDepth=amp;
 }
 return maxDepth;
}
#include "lighting.inc"
#include "occlusion.inc"
#include "paint.inc"
#include "weapon.inc"
static void contact(Track *t,Matrix *bones,int first,int rc,double now,int hd){
 lightActive=0;aoPeak=0;paintPeak=0;
 int grid=first==227||first==234;
 detailBody=grid&&hd;
 double pose[12],scale[3];
 if(!sample_pose(bones,pose,scale)){tracking=0;fix.key=NULL;t->stowFrames=0;return;}
 int state=local_route(now,pose,scale[2]);
 activeWrap=selected?profileFor(selected->rig->sid):NULL;
 weaponGrip=detailBody&&bowOn&&rc>0&&gun_pose(bones);
 if(selected)state=viewPhase(selected->key,now,state,weaponGrip,gripError);
 else if(weaponGrip&&state==3)state=5;
 memcpy(rawCenter,trace[3],sizeof(rawCenter));
 depthCap=library[0].depth;
 if(!detailBody||rc<=0||!bowOn||state!=3){fix.key=NULL;extraMM=0;t->stowFrames=0;}
 tracking=state;depthNow=0;minGap=9999;
 if(!grid)return;
 int start=first-98;
 double dt=t->contactTime>0?fmin(.08,fmax(0,now-t->contactTime)):.008;
 /* Duplicate bones reproduce the center exactly on exit, startup and toggle. */
 if(!hd||rc<=0||!bowOn){
  memset(t->dent,0,sizeof(t->dent));t->contactTime=0;
  for(int j=0;j<98;j++)bones[start+j]=bones[first+1+6*(j/49)];
  if(hd&&rc>0){
   t->contactTime=now;
   paintPeak=apply_paint(t,bones+start+49,dt,scale,0);
  }else memset(t->paint,0,sizeof(t->paint));
  return;
 }
 t->contactTime=now;
 int baked=state==3&&bake_route(t,dt,pose,scale[2]*.1,now);
 if(!baked){fix.key=NULL;extraMM=0;if(state==3)tracking=4;}
 double num[98]={0},den[98]={0};
 if(baked){
  for(size_t j=0;j<sizeof(skin)/sizeof(*skin);j++){
   const Sample *s=skin+j;
   double pos[3];
   for(int a=0;a<3;a++){
    pos[a]=s->rest[a];
    for(int k=0;k<3;k++)pos[a]+=s->motion[k]/255.*t->xyz[9*s->side+3*k+a];
   }
   double goal=squeeze(pos);
   double sum=(s->weight[0]+s->weight[1]+s->weight[2]+s->weight[3])/255.;
   for(int k=0;k<4&&s->weight[k];k++){
    int ix=s->ix[k];double w=s->weight[k]/255.;
    num[ix]+=goal*w;den[ix]+=sum*w;
   }
  }
 }
 double rise=1-exp(-dt/.020),fall=1-exp(-dt*1000/bowRelease);
 for(int j=0;j<98;j++){
  /* Maximum total detail weight per vertex is 46/255 on the contact side
     and 128/255 on the far side. This bound also holds between samples. */
  double capMM=depthCap*255./(j<49?128:46);
  double target=den[j]>.035?fmin(capMM,1.19*num[j]/den[j]):0;
  t->dent[j]+=(target>t->dent[j]?rise:fall)*(target-t->dent[j]);
  if(t->dent[j]<.005)t->dent[j]=0;
  Matrix m=bones[first+1+6*(j/49)];
  for(int a=0;a<3;a++)m.row[3][a]-=(float)(pose[6+a]*scale[2]*.1*t->dent[j]);
  bones[start+j]=m;
 }
 if(baked||depthMax>0){
  for(size_t j=0;j<sizeof(skin)/sizeof(*skin);j++){
   const Sample *s=skin+j;double off=0;
   for(int k=0;k<4;k++)off+=s->weight[k]/255.*t->dent[s->ix[k]];
   if(off>depthNow)depthNow=off;
  }
 }
 if(depthNow>depthMax)depthMax=depthNow;
 if(baked)lift_after_contact(t,dt);
 lightActive=shade_groove(bones+start+49,t->dent+49,scale);
 lightFrames+=lightActive;
 aoPeak=apply_ao(bones+start+49,t->dent+49,scale);
 aoFrames+=aoPeak>.015;
 paintPeak=apply_paint(t,bones+start+49,dt,scale,baked&&minGap<0);
 paintFrames+=paintPeak>.015;
 if(baked&&depthNow>.10&&minGap<0){touches++;lastContactTime=now;}
}
