/* ASJM-B Tactical, for the installed Stage 1 / K torso pair. */
#include <stdint.h>
#include <math.h>
#include <string.h>
#include "asjm.h"
typedef struct {float row[4][4];} Matrix;
typedef struct {float off[4],weight; uint16_t bone,pad; uint64_t reserved;} Anchor;
typedef struct {float rest[4]; Anchor *anchors; void *vectors; uint16_t bone; uint8_t count,rank,mass,back,flags,pad; uint64_t reserved;} Mass;
typedef struct {Mass *m;void *spring;int parent;uint16_t id,n,ns,rank;int pad;} Strip;
typedef struct {Strip *strips;uint16_t n;} Def;
_Static_assert(sizeof(Anchor)==32 && sizeof(Strip)==32 && sizeof(Mass)==48,"TR11 layout");
typedef struct {double damping,softness,gain,limit; int enabled;} Options;
typedef struct {
 Motion state; double last[12],velocity[6],xyz[18],t,age,peak;
 unsigned long long frames; int torso;
 double dent[98],contactTime,paint[49];int paintRig;
 const void *stowKey,*stowRig;
 double stowSince,stowLast;
 int stowFrames;
} Track;
static const double targets[6][3]={
 {7.69,-9.375,112.452},{9.97,-13.719,112.439},
 {7.6,-8.65,115.25},{8.75,-11.65,115.85},
 {7.55,-8.4,109.35},{9.15,-12.4,108.95}
};
static int close_to(double a,double b,double tolerance){return isfinite(a)&&fabs(a-b)<tolerance;}
static int identify(const Def *d){
 if(!d||d->n!=6||!d->strips)return 0;
 int first=0,anchors=0;
 for(int j=0;j<6;j++){
  const Strip *s=d->strips+j;
  if(s->parent!=6||s->id!=1111+j||s->n!=2||s->ns!=1||!s->m)return 0;
  if(j==0){
   first=s->m->bone;if(first!=129&&first!=136&&first!=227&&first!=234)return 0;
   anchors=s->m->count;if(anchors!=1&&anchors!=2)return 0;
   if(first>=227&&anchors!=2)return 0;
  }
  for(int k=0;k<2;k++){
   const Mass *m=&s->m[k];
   if(m->bone!=first+2*j+k||m->count!=anchors||!m->anchors||m->mass!=255*k||m->rank!=k)return 0;
   for(int c=0;c<3;c++){
    double x=targets[(j%3)*2+k][c]*(c==0&&j<3?-1:1);
    if(!close_to(m->rest[c],x,.003))return 0;
   }
   for(int a=0;a<anchors;a++){
    const Anchor *p=m->anchors+a;
    if(p->bone!=6-a||!close_to(p->weight,anchors==1?1.0:(a?.25:.75),.0001))return 0;
    for(int c=0;c<3;c++){
     double h[2][3]={{0,.938676,105.861742},{0,.693905,100.890486}};
     if(!close_to(p->off[c]+m->rest[c],h[a][c],.006))return 0;
    }
   }
  }
 }
 return first==129||first==227?323574:325607;
}
static double d3(const double *a,const double *b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
static double norm3(double *v){return sqrt(d3(v,v));}
static void cap(double *v,double max){double n=norm3(v);if(n>max)for(int j=0;j<3;j++)v[j]*=max/n;}
static int sample_pose(Matrix *bones,double *pose,double *scale){
 const int rows[]={0,2,1};
 for(int k=0;k<3;k++){
  double *axis=pose+3*k;
  for(int c=0;c<3;c++)axis[c]=bones[6].row[rows[k]][c]*(k==2?-1:1);
  double length=norm3(axis);
  if(!(length>.0001&&length<10))return 0;
  scale[rows[k]]=length;
  for(int c=0;c<3;c++)axis[c]/=length;
  for(int v=0;v<k;v++)if(!(fabs(d3(axis,pose+3*v))<.001))return 0;
 }
 double dv[3];
 for(int c=0;c<3;c++){
  pose[9+c]=bones[6].row[3][c];dv[c]=pose[9+c]-bones[5].row[3][c];
  if(!isfinite(pose[9+c]))return 0;
 }
 double ratio=norm3(dv)/scale[2];
 return ratio>3.0&&ratio<7.5;
}
/* Called once per published actor pose. Animation IDs never drive reset. */
static int solve(Track *t,const Def *def,Matrix *bones,int model,const Options *opt,double now){
 double pose[12],scale[3];
 if(!sample_pose(bones,pose,scale))return -1;
 double dt=now-t->t;
 int first=def->strips[0].m[0].bone;
 for(int j=0;j<6;j++){
  const Matrix *m=bones+first+1+2*j;
  double diff[3];
  for(int c=0;c<3;c++)diff[c]=m->row[3][c]-pose[9+c];
  if(!(norm3(diff)<55*scale[2]))return -2;
 }
 if(!t->frames||dt>.4||dt<0||model!=t->torso||!opt->enabled){
  *t=(Track){0};memcpy(t->last,pose,sizeof(pose));t->t=now;t->torso=model;t->frames=1;
  return 0;
 }
 if(dt>=.0015){
  Input in={0};in.dt=fmin(dt,.1);in.damping=opt->damping;in.softness=opt->softness;
  in.gain=opt->gain;in.limit_mm=opt->limit;in.frame=t->frames+1;
  memcpy(in.axis,pose,9*sizeof(double));
  double v[6]={0};
  for(int c=0;c<3;c++)v[c]=(pose[9+c]-t->last[9+c])*.01/(scale[2]*dt);
  for(int a=0;a<3;a++)for(int c=0;c<3;c++){
   int u=a*3+(c+1)%3,b=a*3+(c+2)%3;
   v[c+3]+=(t->last[u]*pose[b]-t->last[b]*pose[u])/(2*dt);
  }
  if(dt>.09||norm3(v)*dt>1.2||norm3(v+3)*dt>.8){
   in.flags=REBASE;
   memset(v,0,sizeof(v));memset(t->velocity,0,sizeof(t->velocity));
  }
  cap(v,9);cap(v+3,12);
  double blend=1-exp(-dt/.040);
  for(int j=0;j<6;j++)t->velocity[j]+=blend*(v[j]-t->velocity[j]);
  /* The ASJM centre and angular drive already account for rotation. */
  memcpy(in.velocity,t->velocity,sizeof(t->velocity));
  if(asjm_step(&t->state,&in,t->xyz)<0)return -3;
  t->age+=in.dt;t->frames++;t->t=now;memcpy(t->last,pose,sizeof(pose));
 }
 if(t->age<.15)return 0;  /* warm-up, leave native matrices intact */
 Matrix next[6];
 int ids[6];if(!asjm_bones(model,ids))return -4;
 if(first>=227)for(int j=0;j<6;j++)ids[j]+=98;
 for(int j=0;j<6;j++){
  const Mass *mass=&def->strips[j].m[1];
  if(mass->bone!=ids[j])return -4;
  next[j]=bones[ids[j]];
  double *o=t->xyz+3*j;
  double mag=norm3(o);if(!isfinite(mag)||mag>60.0001)return -5;
  if(mag>t->peak)t->peak=mag;
  for(int c=0;c<3;c++){
   double p=pose[9+c];
   for(int a=0;a<3;a++){
    next[j].row[a][c]=bones[6].row[a][c];
    p-=mass->anchors[0].off[a]*bones[6].row[a][c];
    p+=pose[3*a+c]*o[a]*scale[2]*.1;
   }
   if(!isfinite(p))return -5;
   next[j].row[3][c]=(float)p;
  }
 }
 for(int j=0;j<6;j++)bones[ids[j]]=next[j];
 return 1;
}
