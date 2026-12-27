/* Frame stamps come from the normal animation graph. Only consume a stamp
   if the same clip wins the body selection for the fitted adult rig. */
typedef struct {unsigned short frame,kind;} WallMark22;
typedef struct {int id,n,step,bones,loop,count;WallMark22 mark[4];} WallTrack22;
static const WallTrack22 tracks22[]={
#include "walltracks22.inc"
};
static const WallTrack22 *wallTrack22(int id){
 int l=0,h=HCOUNT(tracks22);
 while(l<h){int m=(l+h)/2;if(tracks22[m].id<id)l=m+1;else h=m;}
 return l<HCOUNT(tracks22)&&tracks22[l].id==id?tracks22+l:NULL;
}
typedef struct {const WallTrack22 *track;HId owner;double time,phase;} WallInput22;
static WallInput22 wallInput22;
static void observeWall22(int id,Byte *clip,Byte *node,Byte *graph,double now){
 wallInput22=(WallInput22){0};
 if(!hz.root||!hEnabled||now<hz.blocked||!graph)return;
 const WallTrack22 *t=wallTrack22(id);
 if(!t||*(uint16_t*)(clip+0x3e)!=t->n||*(uint16_t*)(clip+0x40)!=t->step||*(uint16_t*)(clip+0x42)!=t->bones)return;
 int slot=*(int*)(node+0x38);Byte *slots=hptr(graph,0);
 if(!slots||slot<0||slot>=4096)return;
 Byte *pose=hptr(slots,8*slot);if(!pose)return;
 double phase=*(float*)(pose+0xcc)/(double)t->step;
 if(!isfinite(phase)||phase<0||phase>t->n*100000.)return;
 if(t->loop&&phase>=t->n)phase=fmod(phase,t->n);
 if(!t->loop&&phase>t->n+.5)return;
 wallInput22=(WallInput22){t,hz.root,now,phase};
}
