/* Smoothed outer radii, in mm, at seven stations along each stowed wrap. */
static const struct {int id; double radius[7];} wraps[]={
{816324,{4.78045,4.81026,5.34327,4.76454,5.23341,4.75304,4.20620}},
{820123,{4.97235,6.03038,3.86040,5.33111,4.39925,2.52581,1.91939}},
{820194,{2.12948,2.25088,2.31774,2.19423,2.15906,2.10700,2.08411}},
{820371,{6.96496,6.87819,7.02502,6.97917,6.83237,3.97173,1.86314}},
{820615,{3.40333,3.79792,3.86338,3.75516,3.66025,3.50413,3.43469}},
{820874,{5.03282,4.70522,4.75575,5.18520,4.99982,5.48626,3.24482}},
{821123,{2.55993,2.42194,2.89374,3.62530,4.09530,2.96210,2.50869}},
{821254,{6.21470,5.66171,6.37654,6.52503,5.88853,5.13215,5.32142}},
{821377,{3.28936,3.17593,3.23386,3.14735,3.34571,3.27787,4.42604}},
{821902,{5.82908,4.35139,3.62875,5.73183,3.60170,3.22467,3.18267}},
{822061,{4.84047,4.57336,4.43235,4.86281,4.92569,4.66607,4.50843}},
{1235179,{3.71349,3.44973,3.98984,3.46253,3.34941,3.38678,3.31803}}
};
static const double *activeWrap;
static const double *profileFor(int id){
 for(unsigned j=0;j<sizeof(wraps)/sizeof(wraps[0]);j++)if(wraps[j].id==id)return wraps[j].radius;
 return NULL;
}
static double wrapRow(int j){return activeWrap?fmin(1.,fmax(0.,(activeWrap[j]-2.05)/4.95)):0;}
static double wrapping(int j,double u){
 if(!activeWrap)return 0;
 const double q[7]={-377.35,-100,-23,17,43,100,561.9};
 const double x[7]={-14,4,21,38,55,73,88};
 double z=q[j]+u*(q[j+1]-q[j]);
 if(z<x[0])return wrapRow(0);
 for(int k=1;k<7;k++)if(z<=x[k]){
  double a=(z-x[k-1])/(x[k]-x[k-1]);
  return wrapRow(k-1)*(1-a)+wrapRow(k)*a;
 }
 return wrapRow(6);
}
