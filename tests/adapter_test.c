#include "tactical.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 Tactical t={0};Input i={.dt=1./120,.damping=.32,.softness=1,.gain=1,.limit_mm=25.8,
  .axis={1,0,0,0,0,1,0,-1,0}};
 double clean[148][3]={{0}};
 BoneTarget a[6]={0},b[6]={0};
 for(int k=0;k<148;k++)clean[k][2]=112.0;
 #define target(who,model,count,buf) tactical_targets(&t,who,model,&i,i.axis,clean,count,buf)
 assert(target(42,323574,141,a)==6);
 i.frame++;i.dv[1]=.35;
 assert(target(42,323574,141,a)==6);
 assert(a[0].pos_cm[2]<112 && a[5].id==140);
 i.dv[1]=0;
 assert(target(42,323574,141,b)==6);
 for(int k=0;k<6;k++)for(int j=0;j<3;j++)assert(a[k].pos_cm[j]==b[k].pos_cm[j]);
 i.frame++;i.flags=REBASE;i.velocity[2]=15;
 assert(target(42,323574,141,b)==6 && b[0].pos_cm[2]<a[0].pos_cm[2]);
 assert(target(42,325607,141,b)==-2);
 assert(target(42,325607,148,b)==6 && b[0].pos_cm[2]==112 && b[5].id==147);
 assert(target(43,325607,148,b)==6 && b[0].pos_cm[2]==112);
 assert(target(43,111111,148,b)==0 && !t.state.ready);
 puts("PASS adapter, units, rebase, duplicate frame, both rigs, short buffer, actor and outfit changes");
 return 0;
}
