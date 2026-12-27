#include "asjm.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static double peak(const double out[18]) {
    double p=0;
    for (int i=0;i<18;i+=3) {
        double d=hypot(hypot(out[i],out[i+1]),out[i+2]);
        assert(isfinite(d));
        p=fmax(p,d);
    }
    return p;
}
int main(void) {
    Motion s={0};
    Input in={.dt=1.0/120,.softness=1,.damping=.43,.gain=1,
              .limit_mm=26,.axis={1,0,0, 0,1,0, 0,0,1}};
    double out[18], replay[18];
    assert(asjm_step(&s,&in,out)==1 && peak(out)==0);
    in.frame++;
    in.dv[1]=.35;
    assert(asjm_step(&s,&in,out)==1 && peak(out)>0);
    assert(asjm_step(&s,&in,replay)==0 && memcmp(out,replay,sizeof out)==0);
    in.dv[1]=0;
    in.flags=REBASE;
    in.velocity[1]=55;
    Motion ref=s;
    Input ordinary=in;
    ordinary.flags=0;
    ordinary.velocity[1]=0;
    ordinary.frame=++in.frame;
    assert(asjm_step(&ref,&ordinary,replay)==1);
    assert(asjm_step(&s,&in,out)==1 && peak(out)>0);
    assert(memcmp(out,replay,sizeof out)==0);
    in.flags=0;
    for(int i=0;i<1200;i++) {
        ++in.frame;
        assert(asjm_step(&s,&in,out)==1 && peak(out)<=26.000001);
    }
    assert(peak(out)<.001);
    in.frame--;
    assert(asjm_step(&s,&in,out)==-3);
    in.flags=CUT;
    assert(asjm_step(&s,&in,out)==1 && peak(out)==0);
    in.dt=NAN;
    assert(asjm_step(&s,&in,out)==-1);
    in.dt=1./120;
    in.axis[8]=-1;
    assert(asjm_step(&s,&in,out)==-2);
    in.axis[8]=1;
    in.dv[0]=100;
    in.limit_mm=4;
    assert(asjm_step(&s,&in,out)==1 && peak(out)<=4.000001 && peak(out)>3.9);
    puts("PASS rest, duplicate frame, rebase, decay, ordering, cut, validation and travel limit");
}
