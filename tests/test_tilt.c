#include "measurement/tilt_math.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

int main(void) {
    float identity[3] = {0, 0, 1}, output[3];
    float g[3] = {-0.5f, 0, 0.8660254f};
    assert(tilt_reference_valid(identity));
    tilt_rotate(identity, g, output);
    assert(fabsf(tilt_pitch(output) - 30) < 0.001f);
    float reference[3] = {0.05f, -0.08f, sqrtf(1 - 0.05f*0.05f - 0.08f*0.08f)};
    assert(tilt_reference_valid(reference));
    tilt_rotate(reference, reference, output);
    assert(fabsf(tilt_pitch(output)) < 0.001f);
    assert(fabsf(tilt_roll(output)) < 0.001f);
    tilt_rotate(reference, g, output);
    assert(fabsf(hypotf(hypotf(output[0], output[1]), output[2]) - 1) < 0.001f);
    float upside[3] = {0, 0, -1};
    assert(tilt_reference_valid(upside));
    tilt_rotate(upside, upside, output);
    assert(fabsf(output[2] - 1) < 0.001f);
    float edge_y[3] = {0, -1, 0}, edge_x[3] = {-1, 0, 0};
    assert(fabsf(tilt_edge_angle(edge_y, false)) < 0.001f);
    assert(fabsf(tilt_edge_angle(edge_x, true)) < 0.001f);
    /* A tilted side can be zeroed without changing the flat reference. */
    float tilted_side[3] = {0.05f, 0.9987492f, 0};
    float edge_zero = tilt_edge_angle(tilted_side, false);
    assert(edge_zero > 2.8f && edge_zero < 2.9f);
    assert(fabsf(tilt_edge_angle(tilted_side, false) - edge_zero) < 0.001f);
    tilt_rotate(identity, identity, output);
    assert(fabsf(tilt_pitch(output)) < 0.001f);
    float face_up_sensor[3] = {0.96f, -0.102f, 0.617f};
    float screen[3];
    tilt_screen_frame(face_up_sensor, screen);
    assert(tilt_is_flat(screen, false));
    float standing_sensor[3] = {0, 0, 1};
    tilt_screen_frame(standing_sensor, screen);
    assert(!tilt_is_flat(screen, true));
    float baseline[3] = {0, 0, 1};
    float lifted_left[3] = {0.5f, 0, 0.8660254f};
    float lifted_other_axis[3] = {0, 0.5f, 0.8660254f};
    assert(fabsf(tilt_between(baseline, lifted_left) - 30) < 0.001f);
    assert(fabsf(tilt_between(baseline, lifted_other_axis) - 30) < 0.001f);
    assert(fabsf(tilt_between(baseline, baseline)) < 0.001f);
    lifted_left[0] *= 1.5f; lifted_left[2] *= 1.5f;
    assert(fabsf(tilt_between(baseline, lifted_left) - 30) < 0.001f);
    assert(fabsf(tilt_relative_signed(baseline, lifted_left, true)+30)<0.001f);
    float down[3] = {-0.5f,0,0.8660254f};
    assert(fabsf(tilt_relative_signed(baseline,down,true)-30)<0.001f);
    float upright_base[3] = {1,0,0};
    float upright_up[3] = {0.8660254f,0.5f,0};
    float upright_down[3] = {0.8660254f,-0.5f,0};
    assert(fabsf(tilt_relative_signed(upright_base,upright_up,false)-30)<0.001f);
    assert(fabsf(tilt_relative_signed(upright_base,upright_down,false)+30)<0.001f);
    float bad[3] = {1, 0, 0};
    assert(!tilt_reference_valid(bad));
    puts("tilt calibration and orientation tests passed");
}
