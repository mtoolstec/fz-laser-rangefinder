#include "measurement/ab_flow.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static AbTracker t;
static AbReading r;
static uint32_t now;

static void feed(int n, float x, float y, float z, bool busy) {
    float rate[] = {6 + x, -7 + y, z};
    while(n--) ab_update(&t, &r, now += 10, rate, busy);
}

static void first(void) {
    now = UINT32_MAX - 1500;
    ab_reset(&t, &r, now);
    assert(!ab_begin(&t, &r, now));
    feed(120, 0, 0, 0, false);
    assert(r.stage == AbAimA && ab_begin(&t, &r, now));
    assert(!ab_accept(&t, &r, now, 0));
    assert(ab_accept(&t, &r, now, 3000));
    assert(r.stage == AbAimB);
}

static void finish(float angle, float mm) {
    feed(20, 0, 0, 0, false);
    assert(ab_begin(&t, &r, now));
    feed(10, 0, 0, 0, true);
    assert(ab_accept(&t, &r, now, 4000));
    assert(r.stage == AbDone && fabsf(r.angle_deg - angle) < 0.01f);
    assert(fabsf(r.span_mm - mm) < 0.5f);
    assert(!ab_begin(&t, &r, now));
}

int main(void) {
    assert(ab_point_matches(AbAimA, true) && !ab_point_matches(AbAimA, false));
    assert(ab_point_matches(AbAimB, false) && !ab_point_matches(AbAimB, true));
    assert(!ab_point_matches(AbZero, true) && !ab_point_matches(AbDone, false));
    assert(!ab_auto_ready(AbAuto, AbZero, true));
    assert(!ab_auto_ready(AbAuto, AbAimA, false));
    assert(ab_auto_ready(AbAuto, AbAimA, true));
    assert(!ab_auto_ready(AbOff, AbAimA, true));
    assert(!ab_auto_ready(AbAuto, AbDone, true));
    assert(ab_next_frame(AbPreview) == AbPreview);
    assert(ab_next_frame(AbDrain) == AbCapture);
    assert(ab_next_frame(AbCapture) == AbPreview);
    assert(ab_next_frame(AbOff) == AbOff);
    first();
    feed(100, 0, 0, 90, false);
    finish(90, 5000);
    first();
    feed(100, 90, 0, 0, false);
    finish(0, 1000);
    first();
    feed(100, 0, -180, 0, false);
    finish(180, 7000);
    first();
    feed(100, 0, 0, 60, false);
    feed(1, 0, 0, 0, false);
    feed(100, 0, 60, 0, false);
    finish(acosf(0.25f)*57.29578f, sqrtf(19000000));
    first();
    assert(ab_begin(&t, &r, now));
    feed(40, 0, 4, 0, true);
    assert(!ab_accept(&t, &r, now, 4000));
    assert(r.stage == AbAimB);
    ab_update(&t, &r, now + 45, NULL, false);
    assert(r.stage == AbLost);
    first();
    feed(1500, 0, 0, 0, false);
    assert(r.stage == AbLost);
    first();
    feed(1, 0, 0, 510, false);
    assert(r.stage == AbLost);
    ab_reset(&t, &r, now);
    for(int i = 0; i < 120; ++i) feed(1, 0, i%2 ? 1.5f : -1.5f, 0, false);
    assert(r.stage == AbAimA && ab_begin(&t, &r, now));
    for(int i = 0; i < 12; ++i) {
        feed(3, 0, 7, 0, true);
        feed(3, 0, -7, 0, true);
    }
    assert(ab_accept(&t, &r, now, 3000));
    assert(!r.approximate);
    assert(ab_begin(&t, &r, now));
    feed(10, 0, 6, 0, true);
    assert(ab_accept(&t, &r, now, 4000) && r.approximate);
    assert(ab_restart(&t, &r, now + 1000) && r.stage == AbAimA && !r.approximate);
    assert(t.bias[0] == 6 && t.bias[1] == -7);
    puts("A-B geometry and tracking tests passed");
}
