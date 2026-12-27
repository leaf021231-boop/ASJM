#pragma once
#include <stdint.h>
#if defined(_WIN32)
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
 double q[2][13],v[2][13];  /* metres, metres per second */
 double prev[6];            /* world velocities */
 uint64_t frame;
 int ready;
} Motion;
typedef struct {
 double dt,damping,softness,gain,limit_mm;
 double axis[9]; /* world unit vectors of patch x,y,z in that order */
 double velocity[6]; /* world velocity (m/s), world spin (rad/s) */
 double gravity[3]; /* current gravity minus rest gravity, local m/s^2 */
 double dv[6]; /* optional local velocity jumps, linear then angular */
 double loads[2][13]; /* optional modal forces in N */
 uint64_t frame;
 int flags;
} Input;
enum { REBASE=1, CUT=2 }; /* REBASE skips one velocity difference, keeps dynamics */
API void asjm_clear(Motion *s);
API int asjm_step(Motion *s,const Input *in,double xyz_mm[18]);
API int asjm_bones(int torso,int ids[6]);
API int asjm_sample(const Motion *s,int side,double x,double y,double z,double mm[3]);
#ifdef __cplusplus
}
#endif
