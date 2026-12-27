/* 0.5A. Apply only to the 49 duplicate transforms on the diagonal HD grid.
   Work in the rest basis, before the pose transform. The simulation and the
   baked route have already finished, and no correction is carried into them. */
#include "lightfit.inc"
static int lightOn=1, lightActive;
static long long lightFrames;
static int shade_groove(Matrix *grid,const double *dent,const double *scale){
 if(!lightOn||!(scale[2]>.0001)||fabs(scale[0]/scale[2]-1)>.015||fabs(scale[1]/scale[2]-1)>.015)return 0;
 const double width[7]={1,22,12,10,12,22,1};
 double s[49]={0},c[49]={0};
 int active[49],count=0;
 for(int i=0;i<49;i++)if(tiltLimit[i]>0){
  double slope=(dent[i+1]-dent[i-1])*(46./255.)/width[i%7];
  if(!isfinite(slope))return 0;
  if(fabs(slope)<1.e-7)continue;
  double a=tiltLimit[i]*tanh(1.7*slope);
  s[i]=sin(a);c[i]=1-cos(a);
  active[count++]=i;
 }
 if(!count)return 0;
 /* U lies across the string and F points forward. R maps U to cos(a)U-sin(a)F,
    F to sin(a)U+cos(a)F. The least-squares projection removes positional drift
    from these rotations using the actual HD skin weights and rest pivots. */
 double U[3],F[3];
 for(int k=0;k<3;k++){
  U[k]=lateral[0]*grid[0].row[0][k]+lateral[2]*grid[0].row[2][k];
  F[k]=-grid[0].row[1][k];
 }
 for(int j=0;j<49;j++){
  double du=0,df=0;
  for(int h=0;h<count;h++){
   int i=active[h];const double *l=lever[j][i];
   du+=l[0]*c[i]-l[1]*s[i];
   df+=l[0]*s[i]+l[1]*c[i];
  }
  Matrix *m=grid+j;
  for(int k=0;k<3;k++){
   double ru=-c[j]*U[k]-s[j]*F[k],rf=s[j]*U[k]-c[j]*F[k];
   m->row[0][k]+=(float)(lateral[0]*ru);
   m->row[1][k]-=(float)rf;
   m->row[2][k]+=(float)(lateral[2]*ru);
   m->row[3][k]+=(float)(.1*(du*U[k]+df*F[k]));
  }
 }
 return 1;
}
