#pragma once
/* Both heights in millimetres relative to the actor root. Do not differentiate
   across duplicate frames, a rig change, a discontinuity or a pause. */
typedef struct { double last,peak,vel,fast,low; int armed,down; } Track4;
typedef struct { Track4 f[2]; double time,hit,prevdt,accel; int init,side,reason;} Detect4;
static int impact4(Detect4 *q,double right,double left,double now,int gait){
 double a[]={right,left},dt=now-q->time;
 if(gait<1||gait>3||!isfinite(now)||!isfinite(right)||!isfinite(left)||fabs(left)>1200||fabs(right)>1200){
  *q=(Detect4){0};return -1;
 }
 if(q->init&&dt>=0&&dt<.002)return -1;
 if(!q->init||dt<=0||dt>.09||fabs(right-q->f[0].last)>dt*5500+35||fabs(left-q->f[1].last)>dt*5500+35){
  *q=(Detect4){.time=now,.init=1,.side=-1,.hit=now-.5};
  for(int i=0;i<2;i++)q->f[i]=(Track4){.last=a[i],.peak=a[i],.low=a[i],.armed=a[i]>36};
  return -1;
 }
 int hit=-1;
 for(int k=0;k<2;k++){
  Track4 *f=q->f+k;
  double h=a[k],v=(h-f->last)/dt,acc=(v-f->vel)*2/(dt+q->prevdt);
  f->low=fmin(f->low,h);
  if(!f->armed&&h>32&&h-f->low>25){f->armed=1;f->peak=h;f->fast=0;f->down=0;}
  if(f->armed){
   f->peak=fmax(f->peak,h);
   if(v < -100){f->down++;f->fast=fmin(f->fast,v);}
   int brake=q->prevdt>0&&acc>1800&&v>f->fast*.64&&f->fast< -155;
   int approach=v< -90 && h<=10+fmin(12.,-v*.012);
   int plateau=f->down&&h<=12&&fabs(v)<95&&f->fast< -115;
   int lowEnough=h<=25||(brake&&h<=55&&a[1-k]>h+35&&fabs(v)<100);
   if(lowEnough&&f->peak-h>23&&f->down&&(brake||approach||plateau)){
    if(now-q->hit>(gait==1?.23:.155)&&(q->side!=k||now-q->hit>.48)){
     q->hit=now;q->side=k;hit=k;q->reason=brake?1:approach?2:3;q->accel=acc;
    }
    f->armed=0;f->low=h;
   }
  }
  f->last=h;f->vel=v;
 }
 q->time=now;q->prevdt=dt;return hit;
}
