/* The two Stage 1 Tactical leg resources share the same 79+24 skeleton.
   Each patch is driven by its animated parent, never native cloth output. */
static const double lowerRest[6][2][3]={
 {{6.65,7.85,78.9},{6.95,11.6,78.55}},
 {{9.35,6.15,79.25},{12.05,8.4,79.15}},
 {{7.4,6.9,74.8},{7.6,10.1,74.3}},
 {{8.95,-3.45,62},{8.95,-6.65,62}},
 {{12.85,.25,62.5},{16,.25,62.5}},
 {{8.95,4.65,61.5},{8.95,7.65,61.5}}
};
static int lower_id(const Def *d){
 if(!d||d->n!=12||!d->strips)return 0;
 for(int j=0;j<12;j++){
  const Strip *s=d->strips+j;
  int side=j<6?-1:1,leg=side<0?35:6,parent=j%6<2?5:leg;
  if(s->parent!=parent||s->id!=1111+j||s->n!=2||s->ns!=1||!s->m)return 0;
  double org[3]={parent==5?0:side*7.4595,parent==5?1.55734:1.38525,parent==5?87.88886:80.79919};
  for(int k=0;k<2;k++){
   const Mass *m=s->m+k;
   if(m->bone!=79+2*j+k||m->count!=1||!m->anchors||m->mass!=k*255||m->rank!=k)return 0;
   if(m->anchors->bone!=parent||!close_to(m->anchors->weight,1,.0001))return 0;
   for(int c=0;c<3;c++){
    if(!close_to(m->rest[c],lowerRest[j%6][k][c]*(c?1:side),.003)||
       !close_to(m->rest[c]+m->anchors->off[c],org[c],.006))return 0;
   }
  }
 }
 return 1;
}
typedef struct {
 Motion mode[12];
 double last[12][3],vel[12][3],delta[12][3],peak[2],t,age;
 unsigned long long frames;
 int mask;
} Lower;
static int basis(const Matrix *m,double *axis,double *scale){
 const int r[]={0,2,1};
 for(int a=0;a<3;a++){
  double *u=axis+3*a;
  for(int c=0;c<3;c++)u[c]=m->row[r[a]][c]*(a==2?-1:1);
  double n=norm3(u);
  if(!(n>.0001&&n<10))return 0;
  if(a==0)*scale=n;else if(!close_to(n/ *scale,1,.04))return 0;
  for(int c=0;c<3;c++)u[c]/=n;
  for(int k=0;k<a;k++)if(!(fabs(d3(axis+3*k,u))<.001))return 0;
 }
 return 1;
}
static int lower_step(Lower *l,const Def *d,Matrix *bones,const Options profile[2],double now){
 int mask=!!profile[0].enabled+2*!!profile[1].enabled;
 if(!mask){*l=(Lower){0};return 0;}
 double axis[3][9],scale[3],rest[12][3];
 int parents[]={5,35,6};
 for(int k=0;k<3;k++){
  if(!basis(&bones[parents[k]],axis[k],scale+k))return -1;
  if(k){
   double v[3];for(int a=0;a<3;a++)v[a]=bones[parents[k]].row[3][a]-bones[5].row[3][a];
   if(!close_to(norm3(v)/scale[0],10.29,4))return -2;
  }
 }
 for(int j=0;j<12;j++){
  const Strip *s=d->strips+j;
  const Matrix *m=bones+s->parent;
  double err[3];
  for(int c=0;c<3;c++){
   double p=m->row[3][c];
   for(int a=0;a<3;a++)p-=s->m[1].anchors->off[a]*m->row[a][c];
   rest[j][c]=p;
   err[c]=bones[80+j*2].row[3][c]-p;
  }
  if(!(norm3(err)<55*scale[0]))return -2;
 }
 double dt=now-l->t;
 if(!l->frames||dt>.4||dt<0){
  *l=(Lower){0};l->t=now;l->mask=mask;l->frames=1;
  memcpy(l->last,rest,sizeof(rest));return 0;
 }
 if(dt>=.0015){
  for(int j=0;j<12;j++){
   int group=j%6>=3,k=j%6<2?0:1+j/6;
   const Options *o=profile+group;
   double v[3];
   for(int c=0;c<3;c++)v[c]=(rest[j][c]-l->last[j][c])*.01/(scale[k]*dt);
   int cut=dt>.09||norm3(v)*dt>1.2;
   if(cut)memset(l->vel[j],0,sizeof(v));
   else{
    cap(v,10);double blend=1-exp(-dt/.040);
    for(int c=0;c<3;c++)l->vel[j][c]+=blend*(v[c]-l->vel[j][c]);
   }
   Input in={0};
   in.dt=fmin(dt,.1);in.frame=l->frames+1;in.flags=cut?REBASE:0;
   memcpy(in.axis,axis[k],sizeof(in.axis));memcpy(in.velocity,l->vel[j],sizeof(v));
   /* Shorter, more damped thigh modes. Compensate for light Stage 1 skin weights. */
   static const double softness[]={1,.89,.82,.66,.72,.65};
   in.damping=o->damping*(group?1.18:1.0);
   in.softness=o->softness*softness[j%6];
   in.gain=o->gain*(group?1.35:1.4);
   in.limit_mm=o->limit;
   double out[18];
   if(asjm_step(&l->mode[j],&in,out)<0){l->frames=0;return -3;}
   for(int c=0;c<3;c++){
    double x=0;
    for(int a=0;a<3;a++)x+=axis[k][a*3+c]*out[a];
    l->delta[j][c]=x;
   }
  }
  memcpy(l->last,rest,sizeof(rest));l->t=now;l->age+=fmin(dt,.1);l->frames++;
 }
 l->mask=mask;
 if(l->age<.15)return 0;
 Matrix next[12];
 for(int j=0;j<12;j++){
  int group=j%6>=3,k=j%6<2?0:1+j/6;
  if(!(mask&(1<<group)))continue;
  next[j]=bones[d->strips[j].parent];
  double offset[3];
  for(int c=0;c<3;c++){
   /* Blend neighbours within one muscle group on one side only. */
   double x=.64*l->delta[j][c];
   for(int a=0;a<3;a++)x+=.12*l->delta[j/3*3+a][c];
   offset[c]=x;
   next[j].row[3][c]=(float)(rest[j][c]+x*scale[k]*.1);
   if(!isfinite(next[j].row[3][c]))return -5;
  }
  double peak=norm3(offset);
  if(!(peak<60.0001))return -5;
  if(peak>l->peak[group])l->peak[group]=peak;
 }
 for(int j=0;j<12;j++)if(mask&(1<<(j%6>=3)))bones[80+2*j]=next[j];
 return mask;
}
