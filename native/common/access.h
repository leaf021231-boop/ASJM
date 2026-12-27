typedef struct {unsigned short target,source,region,option;HV bias;} SlotTarget;
typedef struct {unsigned count;SlotTarget rows[8];} SlotSet;
#include "slots.inc"
_Static_assert(sizeof(slotMap)/sizeof(*slotMap)==sizeof(layouts)/sizeof(*layouts),"layout mismatch");
static int hasSlots;
static volatile LONG slotMask=0;
static LONG validSlots(const int *values){
 const int maxChoice[5]={0,1,1,1,1};LONG mask=0;
 for(int i=0;i<5;i++)if(values[i]>=1&&values[i]<=maxChoice[i])mask|=(LONG)values[i]<<(3*i);
 return mask;
}
static void slotSettings(void){
 int a[5];const int initial[]={0,0,0,0,0};
 const wchar_t *name[]={L"NeckSlot",L"LeftWristSlot",L"RightWristSlot",L"LeftAnkleSlot",L"RightAnkleSlot"};
 for(int i=0;i<5;i++)a[i]=(int)GetPrivateProfileIntW(L"ASJM",name[i],initial[i],configFile);
 InterlockedExchange(&slotMask,validSlots(a));
}
static void accessoryPose(Matrix *out,unsigned n,const OutfitSwitch *z,LONG selected){
 const SlotSet *slot=slotMap+(z-layouts);
 HV pivot=hr(out+(z->top?6:3),3);
 for(int i=0;i<slot->count;i++){
  const SlotTarget *s=slot->rows+i;
  if(s->source>=n||s->target>=n)continue;
  Matrix *dst=out+s->target,*b=out+s->source;
  if(((selected>>(3*s->region))&7)!=s->option){gearShrink(dst,b,pivot);continue;}
  *dst=*b;hset(dst,3,hadd(hr(b,3),hworld(b,s->bias,1.)));
  for(int j=0;j<3;j++)hset(dst,j,hmul(hr(b,j),16.));
 }
}
