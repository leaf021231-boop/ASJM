/* Compare five distal directions in the right wrist frame. The bow cloth
   can continue updating even when the gun animation hides the string. */
#include "finger.inc"
static double gripError=9;
static int weaponGrip,gripIndex;
static int gun_pose(const Matrix *bones){
 const Matrix *w=bones+12;
 double dirs[5][3],best=405;
 gripError=9;gripIndex=0;
 for(int j=0;j<5;j++){
  const Matrix *finger=bones+15+3*j;
  double u[3]={0};
  for(int a=0;a<3;a++)for(int c=0;c<3;c++)
   u[c]+=distal[j][a]*finger->row[a][c];
  for(int a=0;a<3;a++){
   dirs[j][a]=0;
   for(int c=0;c<3;c++)dirs[j][a]+=w->row[a][c]*u[c];
  }
  double n=norm3(dirs[j]);
  if(!(n>1.e-8&&n<101))return 0;
  for(int a=0;a<3;a++)dirs[j][a]/=n;
 }
 for(size_t g=0;g<sizeof(grasp)/sizeof(*grasp);g++){
  double sum=0;
  for(int j=0;j<5;j++)for(int a=0;a<3;a++){
   double d=dirs[j][a]-grasp[g][j][a];sum+=d*d;
  }
  if(sum<best){best=sum;gripIndex=(int)g+1;}
 }
 gripError=sqrt(best/5.);
 return gripError<.205;
}
