/* M06 grip-relative bake in mm at axial stiffness 75 N, Lr=94% projected span. */
typedef struct {double tension,depth,p[5][3];} Bake;
static const Bake library[1]={
#include "bake.inc"
};
static const double clearance=1.0;
static double taut,depthCap,moveMM,extraMM,rawCenter[3];
static long long routed;
static Route *selected;
typedef struct {const void *key;const BowProfile *rig;double time,unit,forward[3],lift[7],grip[3],axis[3],fraction;} Constraint;
static Constraint fix;
static double dist3(const double*,const double*);
static int fit_bake(double p[8][3],double unit,double out[8][3]){
 if(!(unit>0&&unit<1.01))return 0;
 double axes[3][3],length=dist3(p[6],p[0])/unit;
 if(!(length>600&&length<1500))return 0;
 for(int i=0;i<3;i++){
  axes[1][i]=(p[6][i]-p[0][i])/(unit*length);
  axes[2][i]=(p[0][i]-p[7][i])/unit;
 }
 double d=d3(axes[1],axes[2]);
 for(int i=0;i<3;i++)axes[2][i]-=axes[1][i]*d;
 d=norm3(axes[2]);if(!(d>45&&d<480))return 0;
 for(int i=0;i<3;i++)axes[2][i]/=d;
 for(int i=0;i<3;i++){
  int a=(i+1)%3,b=(i+2)%3;
  axes[0][i]=axes[1][a]*axes[2][b]-axes[1][b]*axes[2][a];
 }
 const Bake *A=library;
 taut=A->tension;
 depthCap=A->depth;
 memcpy(out,p,8*3*sizeof(double));
 for(int i=1;i<=5;i++){
  for(int c=0;c<3;c++){
   /* Use the live grip and orientation, with fixed center spacing.
      Only the two outside string segments change length with the limbs. */
   double s=p[7][c];
   for(int a=0;a<3;a++){
    double off=A->p[i-1][a];
    s+=unit*axes[a][c]*off;
   }
   out[i][c]=s;
  }
  if(!(dist3(p[i],out[i])/unit<88))return 0;
 }
 return 1;
}
static void apply_route(Route *r,Matrix *m,double now){
 moveMM=0;
 if(!bowOn||r->key!=fix.key||r->rig!=fix.rig||now-fix.time>.050||now<fix.time||fix.fraction<=0)return;
 double z[8][3],axis[3];
 if(dist3(r->p[7],fix.grip)>135*fix.unit)return;
 double n=dist3(r->p[0],r->p[6]);if(n<1e-7)return;
 for(int c=0;c<3;c++)axis[c]=(r->p[6][c]-r->p[0][c])/n;
 if(d3(fix.axis,axis)<.975||!fit_bake(r->p,fix.unit,z))return;
 for(int k=1;k<=5;k++){
  for(int c=0;c<3;c++){
   z[k][c]+=fix.forward[c]*fix.unit*fix.lift[k];
   z[k][c]=r->p[k][c]+(z[k][c]-r->p[k][c])*fix.fraction;
  }
  double a=dist3(z[k],r->p[k])/fix.unit;if(!(a<95))return;
  moveMM=fmax(moveMM,a);
 }
 for(int k=1;k<=5;k++)for(int c=0;c<3;c++)m[r->rig->ix[k]].row[3][c]=(float)z[k][c];
 routed++;
}
/* Require distinct captures of a fitted string. During a weapon change the
   handle can reach the back several frames before the string does. */
static int bake_route(Track *t,double dt,const double *pose,double unit,double now){
 double next[8][3];
 if(!selected||now-selected->t>.050||!fit_bake(trace,1.,next)||
    trace[0][1]>-50||trace[6][1]<200||trace[7][2]>-35||dist3(trace[3],next[3])>50){
  t->stowFrames=0;return 0;
 }
 double stamp=selected->t;
 if(!t->stowFrames||t->stowKey!=selected->key||t->stowRig!=selected->rig||
    stamp<t->stowLast||stamp-t->stowLast>.075){
  t->stowSince=stamp;t->stowKey=selected->key;t->stowRig=selected->rig;t->stowFrames=1;
 }else if(stamp>t->stowLast&&t->stowFrames<3)t->stowFrames++;
 t->stowLast=stamp;
 if(t->stowFrames<3||stamp-t->stowSince<.090)return 0;
 if(fix.key!=selected->key||fix.rig!=selected->rig||now-fix.time>.09)memset(&fix,0,sizeof(fix));
 fix.key=selected->key;fix.rig=selected->rig;fix.time=now;fix.unit=unit;
 fix.fraction+= (1-fix.fraction)*(1-exp(-dt/.045));
 memcpy(fix.forward,pose+6,sizeof(fix.forward));memcpy(fix.grip,selected->p[7],sizeof(fix.grip));
 double n=dist3(selected->p[0],selected->p[6]);
 for(int c=0;c<3;c++)fix.axis[c]=(selected->p[6][c]-selected->p[0][c])/n;
 memcpy(trace,next,sizeof(next));
 return 1;
}
/* Recheck the mesh after the active dent. Each row spans two string controls. */
static void lift_after_contact(Track *t,double dt){
 double need[7]={0},sumW[7]={0},sumZ[7]={0},couple[7]={0},fit[7]={0};
 for(size_t i=0;i<sizeof(skin)/sizeof(*skin);i++){
  const Sample *s=skin+i;double pos[3];
  for(int c=0;c<3;c++){
   pos[c]=s->rest[c];
   for(int k=0;k<3;k++)pos[c]+=s->motion[k]/255.*t->xyz[9*s->side+3*k+c];
  }
  for(int k=0;k<4;k++)pos[2]-=t->dent[s->ix[k]]*s->weight[k]/255.;
  for(int j=0;j<6;j++){
   double *a=trace[j],*b=trace[j+1],u=b[0]-a[0],v=b[1]-a[1],den=u*u+v*v;
   if(den<1)continue;
   double x=pos[0]-a[0],y=pos[1]-a[1],w=fmax(0,fmin(1,(u*x+v*y)/den));
   x-=w*u;y-=w*v;double r=x*x+y*y;if(r>9)continue;
   double left=j?1-w:0,right=j<5?w:0;
   double target=pos[2]+clearance+3.55*wrapping(j,w)-1.10*sqrt(r)-a[2]-w*(b[2]-a[2]);
   /* Fit the central groove, allowing small local excursions. A second
      one-sided bound limits deep burial under rapid pose changes. */
   if(target> -2.5 && t->dent[s->ix[0]]>.01){
    double weight=1./(1+2*r);
    double mid=target+.48*sqrt(r);
    sumW[j]+=weight*left*left;sumW[j+1]+=weight*right*right;
    couple[j]+=weight*left*right;
    sumZ[j]+=weight*left*mid;sumZ[j+1]+=weight*right*mid;
   }
   double slack=target-1.65-left*need[j]-right*need[j+1];
   double sum=left*left+right*right;
   if(slack>0&&sum>.18){need[j]+=left*slack/sum;need[j+1]+=right*slack/sum;}
  }
 }
 for(int k=0;k<6;k++)for(int i=1;i<=5;i++){
  double u=sumZ[i]-couple[i-1]*fit[i-1]-couple[i]*fit[i+1];
  fit[i]=fmax(0,fmin(35,u/(sumW[i]+.15)));
 }
 extraMM=0;
 for(int i=1;i<=5;i++){
  double target=fmin(35,fmax(need[i],fit[i]));
  fix.lift[i]+=(target-fix.lift[i])*(1-exp(-dt/(target>fix.lift[i]?.010:.046)));
  extraMM=fmax(extraMM,fix.lift[i]);
 }
}
