#include "height_flow.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    HeightReading h = {.flat_mode=true};
    float flat[3] = {0, 0, 1}, raised[3] = {0.5f, 0, 0.8660254f};
    assert(height_record(&h, 4000, 0, flat));
    assert(h.stage == HeightTopShot && h.horizontal_mm == 4000);
    assert(height_record(&h, 5000, 30, raised));
    assert(h.stage == HeightResult && fabsf(h.rise_mm - 2500) < 0.01f);
    assert(height_record(&h, 6000, 30, raised));
    assert(h.horizontal_mm == 4000 && h.slant_mm == 6000);
    assert(memcmp(flat, h.baseline, sizeof(flat)) == 0);
    assert(fabsf(h.rise_mm - 3000) < 0.01f);
    assert(!height_record(&h, 0, 30, raised));
    assert(!height_record(&h, 6000, NAN, raised));
    assert(h.slant_mm == 6000 && h.horizontal_mm == 4000);
    assert(height_record(&h, 5000, -30, raised));
    assert(fabsf(h.rise_mm + 2500) < 0.01f);
    assert(h.horizontal_mm == 4000);
    assert(height_record(&h, 5000, 0, raised));
    assert(h.rise_mm == 0);
    h = (HeightReading){.flat_mode=true};
    assert(height_record(&h, 2500, 0, flat));
    assert(h.stage == HeightTopShot && h.horizontal_mm == 2500 && !h.slant_mm);
    HeightReading invalid={.flat_mode=false};
    assert(!height_record(&invalid,1000,0,flat));
    assert(invalid.stage==HeightLevelShot && invalid.horizontal_mm==0);
    float bad_gravity[3]={NAN,0,1};
    invalid.flat_mode=true;
    assert(!height_record(&invalid,1000,0,bad_gravity));
    puts("height baseline, repeated shots, failed shot and restart tests passed");
}
