#include "asjm.h"
#ifdef __wasm__
#define HOST_MATH(name) __attribute__((import_module("env"),import_name(#name))) extern double name(double);
HOST_MATH(sin)
HOST_MATH(cos)
HOST_MATH(exp)
HOST_MATH(tanh)
#define sqrt __builtin_sqrt
#define isfinite __builtin_isfinite
#define fabs __builtin_fabs
void *memset(void *p,int c,unsigned long n){volatile unsigned char *b=p;while(n--)*b++=(unsigned char)c;return p;}
void *memcpy(void *p,const void *q,unsigned long n){unsigned char *b=p;const unsigned char *a=q;while(n--)*b++=*a++;return p;}
#else
#include <math.h>
#endif
static const double hz[]={2.15,2.55,3.60,4.10,4.60,4.35,5,6,7.5,7.5,7.5,7.5,7.5};
static const double zeta[]={.30,.28,.36,.32,.37,.36,.40,.50,.48,.48,.48,.48,.48};
static const double mass[]={.29,.32,.24,.1,.09,.085,.08,.065,.04,.04,.04,.04,.04};
static double dot(const double *a,const double *b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
static void cross(const double *a,const double *b,double *r){
 for(int i=0;i<3;i++){int j=(i+1)%3,k=(i+2)%3;r[i]=a[j]*b[k]-a[k]*b[j];}
}
static void unit(double *a){double d=sqrt(dot(a,a));for(int i=0;i<3;i++)a[i]/=d;}
static int valid(const double *a,int n,double bound){
 for(int j=0;j<n;j++)if(!isfinite(a[j])||fabs(a[j])>bound)return 0;
 return 1;
}
API void asjm_clear(Motion *s){if(s)*s=(Motion){0};}
API int asjm_bones(int torso,int ids[6]){
 int first=torso==323574?130:torso==325607?137:0;
 if(!first||!ids)return 0;
 for(int j=0;j<6;j++)ids[j]=first+2*j;
 return 6;
}
API int asjm_sample(const Motion *s,int side,double x,double y,double z,double out[3]){
 if(!s||!out||(side!=0&&side!=1)||z<0||!isfinite(x+y+z)||fabs(x*x+y*y+z*z-1)>.0001)return -1;
 const double *q=s->q[side];
 double a=side?.9:-.9;
 double center[][3]={{-a,0,.436},{a,0,.436},{0,-.84,.543},{0,.84,.543},{0,0,1}};
 double n[]={x/67,y/74,(z+28*z*y/74)/86},normal=q[7];
 unit(n);
 for(int i=0;i<5;i++)if(q[8+i]!=0){
  unit(center[i]);
  double r[]={x-center[i][0],y-center[i][1],z-center[i][2]};
  normal-=q[8+i]*exp(-dot(r,r)/(2*.36*.36));
 }
 double t=z>.625?1:1.6*z,w=1000*t*t*(3-2*t);
 out[0]=w*(q[0]-74*y*q[5]/67+x*q[6]+n[0]*normal);
 out[1]=w*(q[1]+(y<0?y*y*q[3]:0)-z*q[4]+x*q[5]-y*q[6]+n[1]*normal);
 out[2]=w*(q[2]+74*y*q[4]/86+n[2]*normal);
 return 0;
}
static void output(const Motion *s,double limit,double *out){
 for(int side=0;side<2;side++){
  double *p=out+side*9;
  asjm_sample(s,side,0,0,1,p);
  asjm_sample(s,side,0,.6,.8,p+3);
  asjm_sample(s,side,0,-.6,.8,p+6);
  double peak=0;
  for(int i=0;i<9;i+=3){double d=sqrt(dot(p+i,p+i));if(d>peak)peak=d;}
  double knee=limit*.6;
  if(peak>knee){
   double scale=(knee+(limit-knee)*tanh((peak-knee)/(limit-knee)))/peak;
   for(int j=0;j<9;j++)p[j]*=scale;
  }
 }
}
API int asjm_step(Motion *s,const Input *in,double out[18]){
 if(!s||!in||!out)return -1;
 double dt=in->dt;
 if(!(dt>=0&&dt<=.25&&in->damping>=0&&in->damping<=1.9&&in->softness>=.25&&in->softness<=4&&in->gain>=0&&in->gain<=4&&in->limit_mm>=1&&in->limit_mm<=60))return -1;
 if(!valid(in->velocity,6,1000)||!valid(in->gravity,3,100)||!valid(in->dv,6,200)||!valid(in->axis,9,1.001)||!valid(in->loads[0],13,500)||!valid(in->loads[1],13,500))return -1;
 const double *a=in->axis;
 for(int i=0;i<3;i++)for(int j=0;j<=i;j++)
  if(fabs(dot(a+3*i,a+3*j)-(i==j))>.001)return -2;
 double right[3];cross(a,a+3,right);if(dot(right,a+6)<.999)return -2;
 if(in->flags&CUT)asjm_clear(s);
 if(s->ready&&in->frame<s->frame)return -3;
 if(s->ready&&in->frame==s->frame){output(s,in->limit_mm,out);return 0;}
 int base=!s->ready||(in->flags&REBASE)||dt==0;
 double delta[6],kick[6],spin[3];
 for(int j=0;j<6;j++)delta[j]=base?0:in->velocity[j]-s->prev[j];
 for(int j=0;j<3;j++){
  const double *axis=a+3*j;
  kick[j]=dot(axis,delta)+in->dv[j];
  kick[j+3]=dot(axis,delta+3)+in->dv[j+3];
  spin[j]=dot(axis,in->velocity+3);
 }
 if(dt>0)for(int side=0;side<2;side++){
  double arm[]={side?.069:-.069,-.010,.050},dw[3],t[3],radial[3],k[13]={0},acc[13]={0};
  cross(kick+3,arm,dw);cross(spin,arm,t);cross(spin,t,radial);
  for(int j=0;j<3;j++){
   k[j]=-in->gain*(kick[j]+dw[j]);
   acc[j]=in->gravity[j]-in->gain*radial[j];
  }
  k[3]=.35*k[1];k[4]=-.032*in->gain*kick[3];k[5]=-.032*in->gain*kick[5];
  acc[3]=.35*acc[1];
  for(int i=0;i<13;i++){
   double w=6.283185307179586*hz[i]/sqrt(in->softness);
   double b=w*zeta[i]*in->damping,r=sqrt(w*w-b*b);
   double e=exp(-dt*b),C=e*cos(dt*r),S=e*sin(dt*r)/r;
   double q=s->q[side][i],v=s->v[side][i]+k[i],f=acc[i]+in->loads[side][i]/mass[i];
   s->q[side][i]=(C+b*S)*q+S*v+(1-C-b*S)*f/(w*w);
   s->v[side][i]=-w*w*S*q+(C-b*S)*v+S*f;
  }
 }
 s->frame=in->frame;s->ready=1;
 for(int i=0;i<6;i++)s->prev[i]=in->velocity[i];
 output(s,in->limit_mm,out);
 return 1;
}
#ifdef __wasm__
static Motion demo;
static Input sample;
static double outbuf[18];
API void reset(void){asjm_clear(&demo);sample=(Input){0};sample.axis[0]=sample.axis[4]=sample.axis[8]=1;}
API double run(double dt,double damp,double soft,double gain,double limit,double vy,double x,double y,double z,int cut){
 sample.dt=dt;sample.damping=damp;sample.softness=soft;sample.gain=gain;sample.limit_mm=limit;
 sample.dv[1]=vy;sample.dv[3]=x;sample.dv[4]=y;sample.dv[5]=z;
 sample.flags=cut?CUT:0;sample.frame++;
 if(asjm_step(&demo,&sample,outbuf)<0)return -1000;
 return outbuf[10];
}
API double value(int i){return i>=0&&i<18?outbuf[i]:0;}
#endif
