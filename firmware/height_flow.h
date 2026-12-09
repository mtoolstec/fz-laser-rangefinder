#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { HeightLevelShot, HeightTopShot, HeightResult } HeightStage;
typedef struct {
    HeightStage stage;
    float horizontal_mm, rise_mm, elevation_deg;
    float baseline[3];
    bool flat_mode;
    uint32_t slant_mm;
} HeightReading;

/* Result shots replace only the top measurement, retaining the first baseline. */
bool height_record(HeightReading* reading, uint32_t distance, float angle, const float gravity[3]);
