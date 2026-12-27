/* Heelz H2. Render-only rigid joint corrections, applied to a copy of each pose. */
#pragma once
typedef struct { double x,y,z; } HV;
typedef struct { unsigned short id,start,n,step,bones,loop,sub,dense; } HProfile;
typedef struct { HV shift,pole,knee,ankle,back; double pitch; } HLeg;
typedef struct { HV shift; HLeg leg[2]; } HSample;
#include "h2data.inc"
#define HCOUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
static const HProfile *hpGet(int id){
 int i=0,n=HCOUNT(hProfiles);
 while(i<n){int j=(i+n)/2; if(hProfiles[j].id<id)i=j+1;else n=j;}
 return i<HCOUNT(hProfiles)&&hProfiles[i].id==id?hProfiles+i:NULL;
}
static int hpScene(int id){
 int i=0,n=HCOUNT(hScenes);
 while(i<n){int j=(i+n)/2;if(hScenes[j]<id)i=j+1;else n=j;}
 return i<HCOUNT(hScenes)&&hScenes[i]==id;
}
static HV hv(double x,double y,double z){return (HV){x,y,z};}
static HV hr(const Matrix *m,int i){return hv(m->row[i][0],m->row[i][1],m->row[i][2]);}
static void hset(Matrix *m,int i,HV p){m->row[i][0]=(float)p.x;m->row[i][1]=(float)p.y;m->row[i][2]=(float)p.z;}
static HV hadd(HV a,HV b){return hv(a.x+b.x,a.y+b.y,a.z+b.z);}
static HV hsub(HV a,HV b){return hv(a.x-b.x,a.y-b.y,a.z-b.z);}
static HV hmul(HV v,double x){return hv(x*v.x,x*v.y,x*v.z);}
static HV hmix(HV a,HV b,double t){return hadd(a,hmul(hsub(b,a),t));}
static double hdot(HV a,HV b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static HV hcross(HV a,HV b){return hv(a.y*b.z-b.y*a.z,a.z*b.x-b.z*a.x,a.x*b.y-b.x*a.y);}
static double hlen(HV x){return sqrt(hdot(x,x));}
static HV hunit(HV x){return hmul(x,1/fmax(1.e-12,hlen(x)));}
static HV hproj(HV a,HV axis){return hsub(a,hmul(axis,hdot(a,axis)));}
static HV hworld(const Matrix *b,HV a,double sc){
 return hmul(hadd(hadd(hmul(hr(b,0),a.x),hmul(hr(b,1),a.y)),hmul(hr(b,2),a.z)),1/sc);
}
static int hsample(const HProfile *p,double phase,HSample *out){
 if(!p||!(phase>=0&&phase<=p->n+.001))return 0;
 phase=fmin(phase,p->loop?p->n:p->n-1);
 phase*=p->sub;int i=(int)phase;double t=phase-i;i%=p->dense;
 const HSample *a=hSamples+p->start+i,*b=hSamples+p->start+(i+1)%p->dense;
 out->shift=hmix(a->shift,b->shift,t);
 for(int s=0;s<2;s++){
  const HLeg *x=a->leg+s,*y=b->leg+s; HLeg *g=out->leg+s;
  g->shift=hmix(x->shift,y->shift,t);g->pole=hmix(x->pole,y->pole,t);
  g->knee=hmix(x->knee,y->knee,t);g->ankle=hmix(x->ankle,y->ankle,t);
  g->back=hmix(x->back,y->back,t);g->pitch=x->pitch+(y->pitch-x->pitch)*t;
 }
 return 1;
}
typedef struct {HV from,to,axis;double c,s;} HJoint;
typedef struct { HV delta; HJoint joint[6]; double mm,blend; int id; } HChange;
static HJoint hjoint(HV p,HV q,HV a,HV b){
 a=hunit(a);b=hunit(b); HV n=hcross(a,b);
 return (HJoint){p,q,hunit(n),hdot(a,b),hlen(n)};
}
static HV hrot(HJoint j,HV v){
 return hadd(hadd(hmul(v,j.c),hmul(hcross(j.axis,v),j.s)),hmul(j.axis,(1-j.c)*hdot(j.axis,v)));
}
static int hsegment(int i){
 // Tactical base legs and auxiliaries. The 24 additional ASJM drivers follow
 // the same parents as their respective stock vertices.
 if(i>=79&&i<103){int j=(i-79)/2;return j%6<2?-1:j<6?3:0;}
 int base=i>=35?35:6;int k=i-base;
 return k<0||k>=29?-1:(base==6?0:3)+(k>=2&&k<=6?2:k>0&&k<18?1:0);
}
#include "expand.inc"
static void fitShoes(Matrix *out){
 // The six auxiliary joints have zero influence on all original vertices.
 // Copy only in the temporary leg palette. Retain original ankle and toe axes.
 for(int u=0;u<6;u++){
  int base=u<3?7:36, part=u%3;
  Matrix *dst=out+base+3+part, *src=out+base+part;
  HV bias=hworld(src,shoeBias[u],1.);
  *dst=*src;
  hset(dst,3,hadd(hr(src,3),bias));
  for(int row=0;row<3;row++)hset(dst,row,hmul(hr(src,row),SHOE_SCALE));
 }
}
static void hcopy(Matrix *out,const Matrix *in,int n,const HChange *c,int legs){
 memcpy(out,in,(size_t)n*sizeof(Matrix));
 if(!c->id)return;
 for(int i=0;i<n;i++){
  int j=legs?hsegment(i):-1;
  if(j<0)hset(out+i,3,hadd(hr(in+i,3),c->delta));
  else{
   HJoint t=c->joint[j];
   // Transport the ball pivot with the rear foot but retain tread orientation.
   if(i!=9&&i!=38)for(int a=0;a<3;a++)hset(out+i,a,hrot(t,hr(in+i,a)));
   hset(out+i,3,hadd(t.to,hrot(t,hsub(hr(in+i,3),t.from))));
  }
 }
 if(legs&&n>=42)fitShoes(out);
}
static int hsolve(HChange *out,const Matrix *b,const HProfile *p,double phase,double mix,double *residual){
 HSample v;*residual=0;
 if(!hsample(p,phase,&v)||!(mix>0&&mix<=1))return 0;
 const Matrix *pel=b+5;
 double sc=hlen(hr(pel,0)),unit=sc*.1;
 if(!(sc>.0001&&sc<10&&fabs(hlen(hr(pel,2))/sc-1)<.04&&fabs(hlen(hr(pel,1))/sc-1)<.04))return 0;
 HChange r={0}; r.id=p->id;r.blend=mix;r.mm=hlen(v.shift)*mix;
 r.delta=hmul(hworld(pel,v.shift,sc),unit*mix);
 if(!(r.mm<=115&&hlen(r.delta)<116*unit))return 0;
 for(int side=0;side<2;side++){
  const Matrix *leg=b+(side?35:6); HLeg l=v.leg[side];
  HV a=hr(leg,3),k=hr(leg+1,3),f=hr(leg+2,3);
  HV ak=hsub(k,a),af=hsub(f,a);
  double u=hlen(ak)/unit,w=hlen(hsub(f,k))/unit;
  double e1=hlen(hsub(hmul(ak,1/unit),hworld(pel,l.knee,sc)));
  double e2=hlen(hsub(hmul(af,1/unit),hworld(pel,l.ankle,sc)));
  double e3=hlen(hsub(hunit(hr(leg+2,1)),hworld(pel,l.back,sc)));
  *residual=fmax(*residual,e2);
  if(!(u>340&&u<430&&w>286&&w<365&&e1<95&&e2<145&&e3<.68))return 0;
  HV x=hadd(a,r.delta), y=hadd(f,hmul(hworld(pel,l.shift,sc),mix*unit));
  HV axis=hunit(hsub(y,x));double dist=hlen(hsub(y,x))/unit;
  if(!(dist>fabs(u-w)+.1&&dist<u+w+18))return 0;
  dist=fmin(dist,u+w-.0001);
  HV pole=hproj(hworld(pel,l.pole,sc),axis);
  HV current=hproj(ak,hunit(af));
  if(hlen(current)>unit*4){
   HV real=hunit(hproj(current,axis));
   if(hdot(real,pole)<.35&&hlen(current)>unit*25)return 0;
   // Keep live IK bend when it differs appreciably from the saved pose.
   double t=fmin(1,fmax(1-mix,(e1+e2-2)*.012));
   pole=hmix(pole,real,t);
  }
  if(!(hlen(pole)>.06))return 0;
  double t=(u*u-w*w+dist*dist)/(2*dist),s=sqrt(fmax(0,u*u-t*t));
  HV z=hadd(x,hmul(axis,unit*dist));
  HV m=hadd(hadd(x,hmul(axis,t*unit)),hmul(hunit(pole),s*unit));
  HJoint *q=r.joint+3*side;
  q[0]=hjoint(a,x,ak,hsub(m,x));q[1]=hjoint(k,m,hsub(f,k),hsub(z,m));
  HV pitchAxis=hunit(hr(leg+2,0));
  if(!(q[0].c>.85&&q[1].c>.85&&hlen(pitchAxis)>.99))return 0;
  q[2]=(HJoint){f,z,pitchAxis,cos(l.pitch*mix),sin(l.pitch*mix)};
 }
 *out=r;return 1;
}
