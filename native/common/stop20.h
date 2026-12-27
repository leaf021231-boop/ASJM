/* Keep transition audio on the verified Heelz pose. Multiple rig passes
   can sample the same animation; consume each run only once. */
static struct {
 HId owner;
 double fast,start,sprint,observed,rearm;
 int pending,ready;
} stopState20;
static int stopKind20(int id){
 switch(id){
 case 14889:case 14892:case 14771:return PLANT20;
 case 14948:case 14950:case 14951:case 14952:case 14953:return PIVOT20;
 default:return 0;
 }
}
static void resetStop20(HId owner){
 stopState20=(typeof(stopState20)){.owner=owner};
 stepsAfter20=0;
}
static void noticeStop20(int id,double now){
 if(stopState20.owner!=hz.root)resetStop20(hz.root);
 int kind=stopKind20(id);
 if(!kind||now<quietUntil7||!fsEnabled)return;
 stopState20.observed=now;
 if(!stopState20.ready)return;
 if(kind==PIVOT20||!stopState20.pending)stopState20.pending=kind;
}
static void stop20(int id,int mode,double now,double height,int foot){
 if(stopState20.owner!=hz.root)resetStop20(hz.root);
 typeof(stopState20)*s=&stopState20;
 if(jump5.armed||mode==11||now<jump5.lock||now<quietUntil7||now<hz.blocked){
  s->ready=s->pending=0;s->fast=s->sprint=0;return;
 }
 if(now<s->rearm)return;
 /* A run layer can keep publishing under an entire pivot. Rearm only
    once the outgoing clip has actually left the blend. */
 if(!s->ready&&s->observed&&now-s->observed<.115){s->fast=0;return;}
 int gait=riskGait(id),kind=stopKind20(id);
 if(now-s->observed>.115)s->pending=0;
 if(s->pending)kind=s->pending;
 if(!kind&&s->ready&&turnClip5(id))kind=PIVOT20;
 if(!kind&&(gait==RUN||gait==SPRINT)){
  if(!s->fast||now-s->fast>.18||now<s->fast){s->start=now;s->ready=0;}
  s->fast=now;if(gait==SPRINT)s->sprint=now;
  if(now-s->start>=.13)s->ready=1;
  return;
 }
 if(!s->ready||now-s->fast>.30||now<s->fast){s->ready=0;s->pending=0;return;}
 if(!kind&&(id==1440||id==15214||id==15136))kind=PLANT20;
 if(!kind||height>38||now-jump5.last<.065)return;
 if(kind==PLANT20&&s->sprint&&now-s->sprint<=.38)kind=BRAKE20;
 s->ready=s->pending=0;s->fast=s->sprint=0;
 s->rearm=now+.38;stepsAfter20=now+(kind==PLANT20?.17:.34);
 fs.q=(Detect4){0};
 cue20(kind,foot,now);
}
