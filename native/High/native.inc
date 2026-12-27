// Only the appended tail of a private draw palette is simulated.
// The native cloth objects, bone indices, and animation buffers remain unchanged.
typedef struct {
 HId owner;
 const NativeMap *map;
 double time;
 Track top;
 Lower low;
 Matrix prior[104],current[104];
} NativeState;
static NativeState ns[2];
static int nativeUpper, nativeLower;
static unsigned long long updates[2];
static double nativeAmp[2];
static int destBone(int upper,int i){
 return upper?(i<98?129+i:228+2*(i-98)):80+2*i;
}
static void nativePose(const NativeMap *map,HId own,Matrix *out,Matrix *past,double now,HV delta){
 int upper=map->layout.top,region=!upper,base=map->base,num=upper?104:12;
 AcquireSRWLockExclusive(&lock);
 NativeState *state=ns+region;
 int fresh=state->owner!=own||state->map!=map||now-state->time>.4||now<state->time;
 if(fresh){memset(state,0,sizeof(*state));state->owner=own;state->map=map;}
 if(fresh||now-state->time>=.001){
  Matrix temp[239]={0};Strip strips[12]={0};Mass masses[12][2]={0};Anchor anchors[12]={0};
  Def d={.strips=strips,.n=upper?6:12};
  for(int j=0;j<(upper?129:79);j++){
   temp[j]=out[map->src[j]];
   hset(temp+j,3,hsub(hr(temp+j,3),delta));
  }
  for(int j=0;j<d.n;j++){
   int src=upper?6:j%6<2?5:j<6?35:6;
   int id=upper?228+2*j:80+2*j;
   strips[j].parent=src;strips[j].m=masses[j];
   masses[j][1].bone=id;masses[j][1].anchors=anchors+j;masses[j][1].count=1;
   masses[j][0].bone=id-1;
   const double *o=upper?nativeChest[j]:nativeLeg[j];
   for(int k=0;k<3;k++)anchors[j].off[k]=(float)-o[k];
   temp[id]=temp[src];
   hset(temp+id,3,hadd(hr(temp+src,3),hworld(temp+src,hv(o[0],o[1],o[2]),1.)));
  }
  int rc;
  if(upper){
   nativeUpper=map->layout.model;matched++;torso=nativeUpper;
   rc=solve(&state->top,&d,temp,323574,cfg,now);
   contact(&state->top,temp,227,rc,now,1);
   if(rc>0)written++;
   peaks[0]=state->top.peak;
  }else{
   nativeLower=map->layout.model;lowerMatches++;
   rc=lower_step(&state->low,&d,temp,cfg+1,now);
   if(rc>0){glutes+=!!(rc&1);thighs+=!!(rc&2);}
   peaks[1]=state->low.peak[0];peaks[2]=state->low.peak[1];
  }
  nativeAmp[region]=0;
  if(!fresh)memcpy(state->prior,state->current,sizeof(Matrix)*num);
  for(int j=0;j<num;j++){
   int idx=destBone(upper,j);
   Matrix x=temp[idx];
   hset(&x,3,hadd(hr(&x,3),delta));
   state->current[j]=x;
   int p=upper?6:strips[j].parent;
   int slot=upper?(j<98?(j/49)*3:j-98):j;
   const double *o=upper?nativeChest[slot]:nativeLeg[slot];
   HV start=hadd(hr(temp+p,3),hworld(temp+p,hv(o[0],o[1],o[2]),1.));
   double travel=10*hlen(hsub(hr(temp+idx,3),start))/fmax(.0001,hlen(hr(temp+p,0)));
   if((!upper||j>=98)&&travel>nativeAmp[region])nativeAmp[region]=travel;
  }
  if(fresh)memcpy(state->prior,state->current,sizeof(Matrix)*num);
  state->time=now;lastMatch[region]=now;status[region]=rc;updates[region]++;
 }
 memcpy(out+base,state->current,num*sizeof(Matrix));
 if(past)memcpy(past+base,state->prior,num*sizeof(Matrix));
 ReleaseSRWLockExclusive(&lock);
}
