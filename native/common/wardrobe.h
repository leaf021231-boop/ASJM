#include "outfits.inc"
static const HRig *altLeg;
static double altTime;
static unsigned long long altSamples;
static const HRig *altMatch(Cloth *c){
 if(!c||c->n!=2||!c->def||c->def->n!=2||!c->def->strips)return NULL;
 Strip *first=c->def->strips;int tag=first->id-12320;
 if(tag<0||tag>=12||tag%2)return NULL;
 const HRig *r=wardrobe+tag/2;
 for(int j=0;j<2;j++){
  Strip *s=first+j;
  if(!s->m||s->id!=12320+tag+j||s->parent!=r->index[5]||s->n!=2||s->ns!=1)return NULL;
  for(int k=0;k<2;k++){
   Mass *m=s->m+k;
   if(m->bone!=r->globals+j*2+k||m->count!=1||!m->anchors||m->anchors->bone!=s->parent||fabs(m->rest[0]-(j?1.2:-1.2))>.001)return NULL;
  }
 }
 return r;
}
static void hGather(Matrix *canonical, const Matrix *p,const HRig *r){
 for(int i=0;i<79;i++)canonical[i]=p[r->index[i]==255?3:r->index[i]];
}
static int hWardrobeCopy(Matrix *out,const Matrix *src,unsigned n,const HChange *change,int lower,const HRig *r,int climb){
 if(!lower||!r){
  if(change){hcopy(out,src,n,change,lower);return 1;}
  return wearOnly(out,src,n,climb);
 }
 if(n<r->globals)return 0;
 Matrix in[79],result[79];hGather(in,src,r);
 if(change)hcopy(result,in,79,change,1);
 else if(!wearOnly(result,in,79,climb))return 0;
 memcpy(out,src,n*sizeof(Matrix));
 if(change)for(int i=0;i<n;i++)hset(out+i,3,hadd(hr(src+i,3),change->delta));
 for(int i=0;i<79;i++)if(r->index[i]!=255)out[r->index[i]]=result[i];
 return 1;
}
static int hFrozenRig(Matrix *p,unsigned n){
 if(!altLeg)return hFrozen(p);
 if(n<altLeg->globals)return 0;
 Matrix m[79];hGather(m,p,altLeg);return hFrozen(m);
}
