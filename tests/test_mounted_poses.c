#include "tilt_math.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

/* Recorded on this assembled Board 1.0, with the beam pointing left. */
int main(void) {
    const float flat[3]={.9592f,-.0981f,.6172f};
    const float flat_up[3]={.8921f,-.4702f,.6674f};
    const float edge[3]={-.1117f,-.1044f,1.5653f};
    const float edge_up[3]={-.0135f,-.4718f,1.5026f};
    float f[3],fu[3],e[3],eu[3];
    tilt_screen_frame(flat,f);tilt_screen_frame(flat_up,fu);
    tilt_screen_frame(edge,e);tilt_screen_frame(edge_up,eu);
    assert(tilt_is_flat(f,false));
    assert(!tilt_is_flat(e,true));
    float fa=tilt_relative_signed(f,fu,true);
    float ea=tilt_relative_signed(e,eu,false);
    assert(fa>15 && fa<35);
    assert(ea>15 && ea<35);
    assert(-tilt_edge_angle(eu,false)>0);
    /* Virtual left-end-down poses keep the very same pivot and sign rule. */
    float down_flat[3]={.5f,0,.8660254f};
    float normal[3]={0,0,1};
    assert(fabsf(tilt_relative_signed(normal,down_flat,true)+30)<.001f);
    printf("mounted pose tests passed: flat left-up=%.2f, upright left-up=%.2f\n",fa,ea);
}
