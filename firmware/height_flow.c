#include "height_flow.h"
#include <math.h>
#include <string.h>

bool height_record(HeightReading* h, uint32_t distance, float angle, const float gravity[3]) {
    if(!distance) return false;
    if(h->stage == HeightLevelShot) {
        float projected=0;
        unsigned axis=h->flat_mode ? 1 : 2;
        for(unsigned i=0;i<3;++i) {
            if(!isfinite(gravity[i])) return false;
            if(i!=axis) projected+=gravity[i]*gravity[i];
        }
        if(projected<0.01f) return false;
        memcpy(h->baseline, gravity, sizeof(h->baseline));
        h->horizontal_mm = distance;
        h->stage = HeightTopShot;
    } else {
        if(!isfinite(angle) || fabsf(angle) >= 85) return false;
        h->elevation_deg = angle;
        h->slant_mm = distance;
        h->rise_mm = distance * sinf(angle * 0.01745329252f);
        h->stage = HeightResult;
    }
    return true;
}
