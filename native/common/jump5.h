/* Only standard ground jumps and generic airborne clips can arm a landing.
   Do not derive a hit from a gap. A real landing or a grounded foot is required. */
static struct {
 HId owner;
 double take,air,ground,turn,last,lock;
 int turnId,armed,launched;
} jump5;
static int turnClip5(int id){
 return (id>=15151&&id<=15159)||(id>=15164&&id<=15169)||
    id==14949||id==14970||(id>=14966&&id<=14969)||id==16399||id==16401||
    (id>=16402&&id<=16405);
}
static int airborne5(int id){
 return id==14904||id==14977||id==14978||id==14980||id==14985||id==14998||
  id==15172||(id>=15323&&id<=15333)||id==15585||id==15586;
}
static int landed5(int id){return riskGait(id)==4||id==15216||id==14979;}

static void noticeStop20(int id,double now);
static void notice5(int id,float weight,double now){
 if(!hz.root||!hEnabled||now<hz.blocked||weight<.16)return;
 if(jump5.owner!=hz.root)jump5=(typeof(jump5)){.owner=hz.root};
 if(weight>=.30f){noticeStop20(id,now);}
 if(turnClip5(id)){jump5.turn=now;jump5.turnId=id;}
 if(landed5(id))jump5.ground=now;
 if(airborne5(id)&&now>=jump5.lock){
  if(!jump5.armed||now-jump5.air>.32){jump5.launched=0;jump5.take=now;jump5.ground=0;}
  jump5.air=now;jump5.armed=1;
 }
}
