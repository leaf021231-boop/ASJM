#pragma once
#include "asjm.h"
#include <math.h>
/* Host-owned clean positions in model space, in centimetres.
   model_axis holds three unit basis vectors in model space. This computes a
   six-entry override list, never writes the supplied pose or a game process.
   Use a fresh clean pose on each call, before native cloth or with it disabled. */
typedef struct {int id; double pos_cm[3];} BoneTarget;
typedef struct {uint64_t actor; int torso; Motion state;} Tactical;
static inline int tactical_targets(Tactical *ctx,uint64_t actor,int torso,
 const Input *in,const double *model_axis,const double (*clean)[3],
 int count,BoneTarget *targets){
 int ids[6];
 if(!ctx||!actor||!in||!clean||!model_axis||!targets)return -1;
 if(!asjm_bones(torso,ids)){*ctx=(Tactical){0};return 0;}
 if(count<=ids[5])return -2;
 for(int k=0;k<3;k++)for(int l=0;l<=k;l++){
  double d=0;
  for(int j=0;j<3;j++)d+=model_axis[3*k+j]*model_axis[3*l+j];
  if(!isfinite(d)||fabs(d-(k==l))>.001)return -3;
 }
 for(int k=0;k<6;k++)for(int j=0;j<3;j++)
  if(!isfinite(clean[ids[k]][j]))return -4;
 Tactical next=*ctx;
 if(next.actor!=actor||next.torso!=torso){
  next=(Tactical){0};next.actor=actor;next.torso=torso;
 }
 double xyz[18];
 if(asjm_step(&next.state,in,xyz)<0)return -5;
 for(int k=0;k<6;k++){
  targets[k].id=ids[k];
  for(int j=0;j<3;j++){
   double cm=clean[ids[k]][j];
   for(int m=0;m<3;m++)cm+=.1*model_axis[3*m+j]*xyz[3*k+m];
   targets[k].pos_cm[j]=cm;
  }
 }
 *ctx=next;
 return 6;
}
