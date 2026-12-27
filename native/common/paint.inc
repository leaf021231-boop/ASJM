/* The shader owns the baked per-vertex mask. A separate per-driver envelope
   controls its opacity. AO uses the X basis, paint uses the Y/X length ratio. */
static int paintOn=1;
static double paintPeak;
static long long paintFrames;
static double apply_paint(Track *t,Matrix *grid,double dt,const double *scale,int pressed){
 if(!(scale[2]>.0001)||fabs(scale[0]/scale[2]-1)>.00003||fabs(scale[1]/scale[2]-1)>.00003){
  t->paintRig=0;memset(t->paint,0,sizeof(t->paint));return 0;
 }
 /* Store the selected shadow with the actor through the release.
    Encode the rig number in the Z basis relative to the active Y fade. */
 if(pressed&&activeWrap)for(int i=0;i<12;i++)if(activeWrap==wraps[i].radius)t->paintRig=i;
 double rise=1-exp(-dt/.045),fall=1-exp(-dt/.075),peak=0;
 for(int j=0;j<49;j++){
  double depth=t->dent[j+49]*46./255.;
  double p=(pressed&&paintOn)?fmin(1.,fmax(0.,(depth-.25)/4.5)):0;
  double goal=p*p*(3.-2.*p);
  double v=t->paint[j];
  v+=(goal-v)*(goal>v?rise:fall);
  if(v<.001&&goal==0)v=0;
  t->paint[j]=v;
  double spread=v*t->paintRig/11.;
  if(v<=0)continue;
  peak=fmax(peak,v);
  Matrix *m=grid+j;
  double k=sqrt(1+.00012+.008*v)-1,broad=sqrt(1+.00012+.008*spread)-1;
  for(int a=0;a<3;a++){
   double adj=m->row[1][a]*k;
   m->row[1][a]+=(float)adj;
   double wide=m->row[2][a]*broad;
   m->row[2][a]+=(float)wide;
   m->row[3][a]-=(float)(.1*wide*aoCenter[j][2]);
   m->row[3][a]-=(float)(.1*adj*aoCenter[j][1]);
  }
 }
 return peak;
}
