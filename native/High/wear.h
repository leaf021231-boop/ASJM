/* Shoe presentation uses the verified lower mesh even when the body solver
   has yielded to a scene, airborne motion, pose gate, or traversal. */
static int wearPose(HChange *c,const Matrix *in,int climb){
 HChange out={0};out.id=-1;out.blend=1;
 for(int side=0;side<2;side++){
  int i=side?35:6;HJoint *q=out.joint+side*3;
  for(int z=0;z<3;z++){
   HV pivot=hr(in+i+z,3);
   q[z]=(HJoint){pivot,pivot,{1,0,0},1,0};
  }
  HV a=q[0].from,k=q[1].from,f=q[2].from,b=hr(in+i+3,3);
  double sc=hlen(hr(in+i+2,0)),u=hlen(hsub(k,a)),w=hlen(hsub(f,k));
  if(!(sc>.0001&&sc<10&&u>25*sc&&u<50*sc&&w>22*sc&&w<46*sc&&hlen(hsub(b,f))>6*sc&&hlen(hsub(b,f))<20*sc))return 0;
  HV axis=hunit(hr(in+i+2,0));
  double angle=0.8860503925;
  /* Allow for the ankle pitch already authored in a kick or swim cycle. */
  HV shin=hunit(hsub(k,f));
  double native=asin(hclipd(hdot(shin,hunit(hr(in+i+2,1))),-1,1));
  angle=hclipd(angle-.72*fmax(0,native-.14),.29,0.8860503925);
  q[2]=(HJoint){f,f,axis,cos(angle),sin(angle)};
  if(!climb)continue;
  /* Keep the hands and hip fixed on walls. Aim the new toe pivot at the
     original contact. Back off the target if it costs too much knee bend. */
  HV off=hsub(hsub(b,f),hrot(q[2],hsub(b,f)));
  HV ak=hsub(k,a),af=hsub(f,a);
  for(double t=1;t>.05;t*=.65){
   HV goal=hadd(f,hmul(off,t)),v=hsub(goal,a);
   double d=hlen(v);if(!(d>fabs(u-w)+.01*sc&&d<u+w))continue;
   HV dir=hunit(v),bend=hproj(hproj(ak,hunit(af)),dir);
   if(hlen(bend)<.02*sc)continue;
   double along=(u*u+d*d-w*w)/(2*d);
   HV joint=hadd(a,hadd(hmul(dir,along),hmul(hunit(bend),sqrt(fmax(0,u*u-along*along)))));
   HJoint hip=hjoint(a,a,ak,hsub(joint,a)),knee=hjoint(k,joint,hsub(f,k),hsub(goal,joint));
   if(hip.c<.95||knee.c<.95)continue;
   q[0]=hip;q[1]=knee;q[2].to=goal;break;
  }
 }
 *c=out;return 1;
}
static int wearOnly(Matrix *dst,const Matrix *in,int count,int climb){
 if(!in||count<42||count>1024)return 0;
 HChange c;
 if(!wearPose(&c,in,climb))return 0;
 hcopy(dst,in,count,&c,1);return 1;
}
