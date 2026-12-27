/* Local horizon estimate from the moving HD strip. No camera or global AO dependency. */
static int aoOn=1;
static double aoPeak;
static long long aoFrames;
static const double aoCenter[49][3]={
#include "ao_centers.inc"
};
static double cavity(const double *dent,int j){
 static const double cross[7]={-27,-12,-5,0,5,12,27};
 static const double along[7]={-15,4,22,38,54,72,94};
 double z=dent[j]*46./255.;
 if(!(z>.025&&z<13.001))return 0;
 double occ=0;
 for(int dir=0;dir<4;dir++){
  int step=dir&1?1:-1,ix=dir<2?j%7:j/7;
  const double *axis=dir<2?cross:along;
  double horizon=0;
  for(int k=ix+step;k>=0&&k<7;k+=step){
   double span=fabs(axis[k]-axis[ix]);
   if(span>30)break;
   int neighbor=j+(k-ix)*(dir<2?1:7);
   double h=z-dent[neighbor]*46./255.;
   if(h>0)horizon=fmax(horizon,(1.-span/42.)*h/sqrt(h*h+span*span));
  }
  occ+=horizon*(dir<2?.41:.09);
 }
 return fmin(.90,1.16*occ)*fmin(1.,z/2.);
}
static double apply_ao(Matrix *grid,const double *dent,const double *scale){
 if(!aoOn||!(scale[2]>.0001)||fabs(scale[0]/scale[2]-1)>.00003||fabs(scale[1]/scale[2]-1)>.00003)return 0;
 double peak=0;
 for(int j=0;j<49;j++){
  double weight=cavity(dent,j);
  if(weight<=0)continue;
  peak=fmax(peak,weight);
  /* Encode the scalar in basis length. Centering the small scale change on
     each driver's weighted surface centroid minimizes geometric movement. */
  double k=sqrt(1+.008*weight)-1;
  Matrix *m=grid+j;
  for(int a=0;a<3;a++){
   double delta=0;
   for(int i=0;i<3;i++){
    double adj=m->row[i][a]*k;delta+=adj*aoCenter[j][i];
    m->row[i][a]+=(float)adj;
   }
   m->row[3][a]-=(float)(.1*delta);
  }
 }
 return peak;
}
