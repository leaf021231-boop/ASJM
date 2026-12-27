/* H2.1 movement correction. Distances are relative to the original foot at
   this instant, never a guessed world-space ground plane. */
#include "pads.inc"
typedef struct { double rise[2],gap[2],tip[2],pad[2],phaseError; int adapted; } HFit;
static double hclipd(double x,double a,double b){return fmin(b,fmax(a,x));}
static HV hProjection(const Matrix *m,HV up,double sc){
 return hv(hdot(hr(m,0),up)/sc,hdot(hr(m,1),up)/sc,hdot(hr(m,2),up)/sc);
}
static double hDot3(const float *p,HV v){return p[0]*v.x+p[1]*v.y+p[2]*v.z;}
static double hMinimum(const SolePoint *v,int n,HV a,HV b,double ball){
 double z=1.e6;
 for(int k=0;k<n;k++){
  double x=hDot3(v[k].a,a),y=hDot3(v[k].b,b)+ball;
  double h=x+v[k].toe*(y-x);
  if(h<z)z=h;
 }
 return z;
}
#define SOLESET(x) (side?x##L:x##R), (side?HCOUNT(x##L):HCOUNT(x##R))
static double hSupport(const Matrix *m,int side,double unit,HV up,double angle,HFit *fit){
 double sc=10*unit;
 HV a=hProjection(m,up,sc),b=hProjection(m+1,up,sc);
 HV foot=hsub(hr(m+1,3),hr(m,3));
 double rest=hMinimum(SOLESET(bare),a,b,hdot(foot,up)/unit);
 HJoint rot={.axis=hunit(hr(m,0)),.c=cos(angle),.s=sin(angle)};
 double bal=hdot(hrot(rot,foot),up)/unit;
 HV ax=hv(a.x,a.y*rot.c+a.z*rot.s,a.z*rot.c-a.y*rot.s);
 double base=hMinimum(SOLESET(sole),ax,b,bal);
 fit->tip[side]=hMinimum(SOLESET(tip),ax,b,bal)-rest;
 fit->pad[side]=hMinimum(SOLESET(pad),ax,b,bal)-rest;
 return rest-base;
}
static double hScore(const HSample *a,const HV rel[6]){
 double err=0;
 for(int j=0;j<2;j++){
  const HLeg *l=a->leg+j;
  HV x=hsub(l->ankle,rel[3*j]),y=hsub(l->knee,rel[3*j+1]),z=hsub(l->back,rel[3*j+2]);
  err+=hdot(x,x)+.45*hdot(y,y)+14400*hdot(z,z);
 }
 return err;
}
static int hFitAction(int mode,HChange *out,const Matrix *b,const HProfile *p,double phase,double mix,double *residual,HFit *stat,double previous,double dt,int trim){
 HSample v;*residual=0;*stat=(HFit){0};
 if(!(mix>0&&mix<=1)||!hsample(p,phase,&v))return 0;
 const Matrix *pel=b+5;
 double sc=hlen(hr(pel,0)),unit=sc*.1;
 if(!(sc>.0001&&sc<10&&fabs(hlen(hr(pel,2))/sc-1)<.04&&fabs(hlen(hr(pel,1))/sc-1)<.04))return 0;
 HV rel[6],up=hv(0,0,1);
 for(int side=0;side<2;side++){
  const Matrix *m=b+(side?35:6);
  for(int j=0;j<4;j++)for(int k=0;k<3;k++)if(!(fabs(hlen(hr(m+j,k))/sc-1)<.055))return 0;
  HV ak=hsub(hr(m+1,3),hr(m,3)),af=hsub(hr(m+2,3),hr(m,3));
  double u=hlen(ak)/unit,w=hlen(hsub(af,ak))/unit,ball=hlen(hsub(hr(m+3,3),hr(m+2,3)))/unit;
  if(!(u>340&&u<430&&w>286&&w<365&&ball>100&&ball<172&&hlen(af)/unit>(mode?95:150)&&hlen(af)/unit<800))return 0;
  rel[side*3]=hProjection(pel,af,sc*unit);
  rel[side*3+1]=hProjection(pel,ak,sc*unit);
  rel[side*3+2]=hProjection(pel,hr(m+2,1),sc*sc);
  *residual=fmax(*residual,hlen(hsub(rel[side*3],v.leg[side].ankle)));
 }
 /* Retain a rotated coordinate system if the game supplies a non-Z-up rig. */
 if(fabs(hr(pel,2).z/sc)<.50||hr(pel,2).z<0)up=hunit(hworld(pel,v.shift,sc));
 double score=hScore(&v,rel);
 if(!mode&&score>2400){
  for(int j=0;j<p->dense;j++){
   double f=hScore(hSamples+p->start+j,rel);
   if(f+150<score){v=hSamples[p->start+j];score=f;stat->adapted=1;}
  }
 }
 stat->phaseError=sqrt(.5*score);
 double trust=hclipd((120-stat->phaseError)/85,0,1);
 if(mode)trust=0;
 if(trust<1)stat->adapted=1;
 double target=hclipd(hlen(v.shift),15,110);
 if(mode){
  double vertical=0;
  for(int i=0;i<2;i++){
   int j=i?35:6;vertical=fmax(vertical,hdot(hsub(hr(b+j,3),hr(b+j+2,3)),up)/unit);
  }
  target=hclipd((vertical-280)*.336,24,106.504);
  if(mode==7||mode==8)target=fmin(target,26);
  if(mode==4)target=fmin(target,42);
 }
 if(previous>0&&dt>=0&&dt<.1)target=hclipd(target,previous-350*dt,previous+350*dt);
 double lift=target*mix;
 HV ankles[2];double angles[2],wanted[2];
 for(int side=0;side<2;side++){
  const Matrix *m=b+(side?35:6);HLeg l=v.leg[side];
  HV a=hr(m,3),k=hr(m+1,3),f=hr(m+2,3);
  double total=(hlen(hsub(k,a))+hlen(hsub(f,k)))/unit;
  double flex=asin(hclipd(hdot(hr(m+2,1),up)/sc,-1,1));
  double pitch=hclipd(0.8860503925-.80*fmax(0,flex),0.3275450319,0.8860503925);
  angles[side]=(l.pitch*trust+pitch*(1-trust))*mix;
  double raise=hSupport(m+2,side,unit,up,angles[side],stat);
  if(!isfinite(raise)||fabs(raise)>260)return 0;
  /* The tall sole can shorten a rolling step. Allow limited downward travel on profiled steps. */
  double rise=hclipd(raise,0,145)*mix;
  wanted[side]=raise;
  HV xy=hproj(hworld(pel,l.shift,sc),up);
  if(mode){
   HV forward=hproj(hr(m+2,1),up);
   double reach=(mode==3?64:mode==5?56:mode==9||mode==12?52:31);
   xy=hmul(hunit(forward),-reach*angles[side]/0.8860503925);
  }
  HV delta=hadd(hmul(xy,mix),hmul(up,rise));
  HV af=hmul(hsub(f,a),1/unit);
  HV flat=hproj(hadd(af,delta),up);
  double rem=total*total-hdot(flat,flat);
  if(rem<1){delta=hmul(up,rise);flat=hproj(af,up);rem=total*total-hdot(flat,flat);}
  double room=sqrt(fmax(0,rem))+hdot(af,up)+rise;
  if(room<lift&&room<15*mix){
   delta=hmul(up,rise);
   flat=hproj(af,up);room=sqrt(fmax(0,total*total-hdot(flat,flat)))+hdot(af,up)+rise;
  }
  if(!mode&&raise<0&&room>lift+.02){
   double lower=fmin(room-lift-.02,fmin(24,-raise)*mix);
   delta=hsub(delta,hmul(up,lower));room-=lower;
  }
  lift=fmin(lift,fmax(0,room-.01));
  ankles[side]=hadd(f,hmul(delta,unit));
 }
 HChange r={0};r.id=p->id;r.blend=mix;r.mm=lift;r.delta=hmul(up,lift*unit);
 for(int side=0;side<2;side++){
  const Matrix *leg=b+(side?35:6);
  HV a=hr(leg,3),k=hr(leg+1,3),f=hr(leg+2,3),ak=hsub(k,a),af=hsub(f,a);
  double u=hlen(ak)/unit,w=hlen(hsub(f,k))/unit;
  HV x=hadd(a,r.delta),z=ankles[side],axis=hunit(hsub(z,x));
  if(mode){
   /* A tucked knee in cover has almost no room for a change of direction.
      Keep the original bend and scale only the ankle correction. */
   double span=hlen(af)/unit;
   if(span<330){
    HV add=hsub(hsub(z,x),af);
    double maxTravel=fmin(span*.27,.78*(span-fabs(u-w)));
    HV change=hmul(add,hclipd(unit*maxTravel/fmax(1.e-9,hlen(add)),0,1));
    z=hadd(x,hadd(af,change));axis=hunit(hsub(z,x));
   }
  }
  /* Reduce the foot correction about the lifted hip if a long platform
     would otherwise force a knee past its bend guard. Keep bone lengths. */
  HJoint *q=r.joint+3*side;
  HV wantedSpan=hsub(z,x);
  int solved=0;
  for(int attempt=0;attempt<8;attempt++){
   HV span=hmix(af,wantedSpan,1.-attempt*.125);
   double d=hlen(span)/unit;
   if(!(d>fabs(u-w)+1&&d<u+w+1))continue;
   axis=hunit(span);
   d=fmin(d,u+w-.00001);z=hadd(x,hmul(axis,d*unit));
   HV live=hproj(ak,hunit(af)),guide=hproj(hworld(pel,v.leg[side].pole,sc),axis);
   HV pole=hlen(live)>unit*3?hproj(live,axis):guide;
   if(!(hlen(pole)>.001))continue;
   double t=(u*u-w*w+d*d)/(2*d),s=sqrt(fmax(0,u*u-t*t));
   HV m=hadd(hadd(x,hmul(axis,t*unit)),hmul(hunit(pole),s*unit));
   q[0]=hjoint(a,x,ak,hsub(m,x));q[1]=hjoint(k,m,hsub(f,k),hsub(z,m));
   if(q[0].c>.85&&q[1].c>.85){solved=1;break;}
  }
  if(!solved)return 0;
  q[2]=(HJoint){f,z,hunit(hr(leg+2,0)),cos(angles[side]),sin(angles[side])};
  stat->rise[side]=hdot(hsub(z,f),up)/unit;
  stat->gap[side]=stat->rise[side]-wanted[side];
  stat->tip[side]+=stat->rise[side];stat->pad[side]+=stat->rise[side];
 }
 if(trim){
  /* Translate the complete output uniformly. Keep the base lift separate
     so a user offset never feeds back through the rate limiter. */
  HV shift=hmul(up,trim*unit*mix);
  r.delta=hadd(r.delta,shift);
  for(int j=0;j<6;j++)r.joint[j].to=hadd(r.joint[j].to,shift);
  for(int j=0;j<2;j++){
   stat->gap[j]+=trim*mix;stat->tip[j]+=trim*mix;stat->pad[j]+=trim*mix;
  }
 }
 *out=r;return 1;
}
#undef SOLESET

static int hFitPose(HChange *out,const Matrix *b,const HProfile *p,double phase,double mix,double *residual,HFit *stat,double previous,double dt,int trim){
 return hFitAction(0,out,b,p,phase,mix,residual,stat,previous,dt,trim);
}
