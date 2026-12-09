/* Host regression; in-memory SDK mock, no device or real settings writes.
 * cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined \
 *   -Itests/settings_stubs -Ifirmware tests/test_settings.c \
 *   firmware/services/lrf_settings.c firmware/measurement/tilt_math.c -lm -o /tmp/test_settings
 * /tmp/test_settings
 * Rename mock models successful replacement and non-destructive failure; it
 * does not prove SDK/filesystem power-loss atomicity or its rename contract.
 */
#include "services/lrf_settings.h"
#include <flipper_format/flipper_format.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef NDEBUG
#error "Settings regression requires assertions enabled"
#endif

typedef struct {
    bool exists, header_ok, present[7];
    char header[64];
    uint32_t version, integers[5];
    float reference[3], edges[4];
} MockFile;
struct FlipperFormat { MockFile* file; bool writing, open; };
static Storage storage;
static MockFile current, temporary;
static unsigned records, formats, strings, writes, renames;
static unsigned fail_write;
static bool fail_open, fail_close, fail_rename;
static const char* keys[] = {"Speed", "Units", "ScanInterval", "Sound", "Vibration", "LevelReference", "EdgeZero"};
static unsigned key_index(const char* key) {
    for(unsigned i = 0; i < COUNT_OF(keys); ++i) if(strcmp(key, keys[i]) == 0) return i;
    assert(false); return 0;
}
static void clean(void) { assert(records == 0 && formats == 0 && strings == 0); }
static void reset(void) {
    clean();
    memset(&current, 0, sizeof(current)); memset(&temporary, 0, sizeof(temporary));
    writes = renames = fail_write = 0;
    fail_open = fail_close = fail_rename = false;
}
void* furi_record_open(const char* name) { assert(strcmp(name, RECORD_STORAGE) == 0); ++records; return &storage; }
void furi_record_close(const char* name) { assert(strcmp(name, RECORD_STORAGE) == 0 && records); --records; }
bool storage_simply_mkdir(Storage* s, const char* path) { assert(s == &storage && strcmp(path, "/app") == 0); return true; }
FS_Error storage_common_rename(Storage* s, const char* source, const char* destination) {
    assert(s == &storage && strcmp(source, "/app/settings.tmp") == 0 && strcmp(destination, "/app/settings.cfg") == 0);
    ++renames; if(fail_rename) return FSE_INTERNAL;
    assert(temporary.exists); current = temporary; temporary.exists = false; return FSE_OK;
}
FuriString* furi_string_alloc(void) { ++strings; return calloc(1, sizeof(FuriString)); }
void furi_string_free(FuriString* s) { assert(strings); --strings; free(s); }
int furi_string_cmp_str(const FuriString* s, const char* text) { return strcmp(s->text, text); }
FlipperFormat* flipper_format_file_alloc(Storage* s) { assert(s == &storage); ++formats; return calloc(1, sizeof(FlipperFormat)); }
void flipper_format_free(FlipperFormat* ff) { assert(formats && !ff->open); --formats; free(ff); }
bool flipper_format_file_open_existing(FlipperFormat* ff, const char* path) {
    assert(strcmp(path, "/app/settings.cfg") == 0); if(!current.exists) return false;
    ff->file = &current; ff->open = true; return true;
}
bool flipper_format_file_open_always(FlipperFormat* ff, const char* path) {
    assert(strcmp(path, "/app/settings.tmp") == 0); if(fail_open) return false;
    memset(&temporary, 0, sizeof(temporary)); temporary.exists = true;
    ff->file = &temporary; ff->open = ff->writing = true; return true;
}
bool flipper_format_file_close(FlipperFormat* ff) { assert(ff->open); ff->open = false; return !(ff->writing && fail_close); }
bool flipper_format_rewind(FlipperFormat* ff) { assert(ff->open); return true; }
bool flipper_format_read_header(FlipperFormat* ff, FuriString* header, uint32_t* version) {
    assert(ff->open); if(!ff->file->header_ok) return false;
    strcpy(header->text, ff->file->header); *version = ff->file->version; return true;
}
bool flipper_format_read_uint32(FlipperFormat* ff, const char* key, uint32_t* value, size_t count) {
    unsigned i = key_index(key); assert(ff->open && i < 5 && count == 1);
    if(!ff->file->present[i]) return false;
    *value = ff->file->integers[i];
    return true;
}
bool flipper_format_read_float(FlipperFormat* ff, const char* key, float* value, size_t count) {
    unsigned i = key_index(key); assert(ff->open && i >= 5 && count == (i == 5 ? 3U : 4U));
    if(!ff->file->present[i]) return false;
    memcpy(value, i == 5 ? ff->file->reference : ff->file->edges, count * sizeof(float)); return true;
}
static bool write_ok(FlipperFormat* ff) { assert(ff->open && ff->writing); return ++writes != fail_write; }
bool flipper_format_write_header_cstr(FlipperFormat* ff, const char* header, uint32_t version) {
    if(!write_ok(ff)) return false;
    strcpy(ff->file->header, header);
    ff->file->version = version;
    ff->file->header_ok = true;
    return true;
}
bool flipper_format_write_uint32(FlipperFormat* ff, const char* key, const uint32_t* value, size_t count) {
    unsigned i = key_index(key); assert(i < 5 && count == 1); if(!write_ok(ff)) return false;
    ff->file->present[i] = true; ff->file->integers[i] = *value; return true;
}
bool flipper_format_write_float(FlipperFormat* ff, const char* key, const float* value, size_t count) {
    unsigned i = key_index(key); assert(i >= 5 && count == (i == 5 ? 3U : 4U)); if(!write_ok(ff)) return false;
    ff->file->present[i] = true; memcpy(i == 5 ? ff->file->reference : ff->file->edges, value, count * sizeof(float)); return true;
}
static void assert_default(const LrfSettings* s) {
    assert(s->speed == LrfSpeedAuto && s->unit == LrfUnitMeters && s->scan_interval == 1);
    assert(s->sound && s->vibration && s->reference[0] == 0 && s->reference[1] == 0 && s->reference[2] == 1);
    for(unsigned i = 0; i < 4; ++i) assert(s->edge_zero[i] == 0);
}
static void seed(uint32_t version) {
    reset(); current.exists = current.header_ok = true; strcpy(current.header, "Flipper LRF Settings"); current.version = version;
    for(unsigned i = 0; i < 7; ++i) current.present[i] = true;
    current.integers[0] = LrfSpeedFast; current.integers[1] = LrfUnitInches; current.integers[2] = 3;
    current.reference[0] = 0.1f; current.reference[2] = 0.9949874f;
    for(unsigned i = 0; i < 4; ++i) current.edges[i] = (float)i + 1;
}
static void test_defaults_and_steps(void) {
    LrfSettings s; memset(&s, 0xA5, sizeof(s)); lrf_settings_defaults(&s); assert_default(&s);
    assert(lrf_settings_scan_interval_ms(&s) == 1000);
    for(unsigned setting = 0; setting < LrfSettingCount; ++setting) {
        lrf_settings_defaults(&s); unsigned count = setting < 2 ? 3 : setting == 2 ? 4 : 2;
        for(unsigned i = 0; i < count; ++i) lrf_settings_step(&s, (LrfSetting)setting, 1);
        assert_default(&s);
        lrf_settings_step(&s, (LrfSetting)setting, -1);
        if(setting == LrfSettingSpeed) assert(s.speed == LrfSpeedFast);
        if(setting == LrfSettingUnit) assert(s.unit == LrfUnitInches);
        if(setting == LrfSettingScanInterval) assert(s.scan_interval == 0);
        lrf_settings_step(&s, (LrfSetting)setting, 1); assert_default(&s);
        assert(strlen(lrf_settings_label((LrfSetting)setting)) && strlen(lrf_settings_value_label(&s, (LrfSetting)setting)));
    }
    const uint32_t expected[] = {500, 1000, 2000, 5000};
    for(unsigned i = 0; i < 4; ++i) { s.scan_interval = i; assert(lrf_settings_scan_interval_ms(&s) == expected[i]); }
    s.scan_interval = 255; assert(lrf_settings_scan_interval_ms(&s) == 1000);
    reset(); lrf_settings_load(&s); assert_default(&s); clean();
}
static void test_versions(void) {
    for(unsigned v = 1; v <= 4; ++v) {
        seed(v); LrfSettings s; lrf_settings_load(&s); clean();
        assert(s.speed == LrfSpeedFast && s.unit == LrfUnitInches);
        assert(s.scan_interval == (v == 4 ? 3 : 1)); assert(s.sound == (v != 4) && s.vibration == (v != 4));
        if(v >= 3) { assert(memcmp(s.reference, current.reference, sizeof(s.reference)) == 0); assert(memcmp(s.edge_zero, current.edges, sizeof(s.edge_zero)) == 0); }
        else { assert(s.reference[0] == 0 && s.reference[2] == 1); for(unsigned i = 0; i < 4; ++i) assert(s.edge_zero[i] == 0); }
    }
    for(unsigned v = 0; v <= 5; v += 5) { seed(v); LrfSettings s; lrf_settings_load(&s); assert_default(&s); }
    seed(4); current.header_ok = false; LrfSettings s; lrf_settings_load(&s); assert_default(&s);
    seed(4); strcpy(current.header, "Other application"); lrf_settings_load(&s); assert_default(&s); clean();
}
static void test_invalid_and_missing(void) {
    seed(4); for(unsigned i = 0; i < 5; ++i) current.integers[i] = UINT32_MAX;
    current.reference[0] = NAN; current.edges[1] = INFINITY;
    LrfSettings s; lrf_settings_load(&s); assert_default(&s);
    seed(4); memset(current.present, 0, sizeof(current.present)); lrf_settings_load(&s); assert_default(&s);
    const float bad[] = {NAN, INFINITY, -INFINITY, 45.01f, -45.01f};
    for(unsigned j = 0; j < COUNT_OF(bad); ++j) { seed(4); current.edges[2] = bad[j]; lrf_settings_load(&s); for(unsigned i = 0; i < 4; ++i) assert(s.edge_zero[i] == 0); }
    seed(4); memset(current.reference, 0, sizeof(current.reference)); current.edges[0] = -45; current.edges[1] = 45;
    lrf_settings_load(&s); assert(s.reference[2] == 1 && s.reference[0] == 0); assert(s.edge_zero[0] == -45 && s.edge_zero[1] == 45); clean();
}
static void test_save_preserves_calibration_and_failure(void) {
    seed(3); LrfSettings s; lrf_settings_load(&s); float reference[3], edges[4];
    memcpy(reference, s.reference, sizeof(reference)); memcpy(edges, s.edge_zero, sizeof(edges));
    for(unsigned i = 0; i < LrfSettingCount; ++i) lrf_settings_step(&s, (LrfSetting)i, 1);
    assert(lrf_settings_save(&s)); assert(renames == 1 && current.version == 4 && !temporary.exists);
    LrfSettings loaded; lrf_settings_load(&loaded);
    assert(loaded.speed == s.speed && loaded.unit == s.unit && loaded.scan_interval == s.scan_interval && loaded.sound == s.sound && loaded.vibration == s.vibration);
    assert(memcmp(loaded.reference, reference, sizeof(reference)) == 0 && memcmp(loaded.edge_zero, edges, sizeof(edges)) == 0); clean();
    /* Header + five integers + two float arrays: fail every write in turn. */
    for(unsigned failure = 0; failure < 11; ++failure) {
        seed(3); MockFile before = current; lrf_settings_load(&s); s.speed = LrfSpeedSlow;
        if(failure < 8) fail_write = failure + 1;
        else if(failure == 8) fail_open = true;
        else if(failure == 9) fail_close = true;
        else fail_rename = true;
        assert(!lrf_settings_save(&s)); assert(memcmp(&current, &before, sizeof(current)) == 0);
        assert(renames == (failure == 10 ? 1U : 0U)); clean();
        fail_write = 0; fail_open = fail_close = fail_rename = false;
        assert(lrf_settings_save(&s)); lrf_settings_load(&loaded); assert(loaded.speed == LrfSpeedSlow);
        assert(memcmp(loaded.reference, reference, sizeof(reference)) == 0 && memcmp(loaded.edge_zero, edges, sizeof(edges)) == 0); clean();
    }
}
int main(void) {
    test_defaults_and_steps(); puts("PASS defaults, labels, interval values and bidirectional step wrap");
    test_versions(); puts("PASS v1-v3 migration, v4 fields, unsupported versions and headers");
    test_invalid_and_missing(); puts("PASS missing/invalid values, non-finite calibration and edge limits");
    test_save_preserves_calibration_and_failure(); puts("PASS calibration preservation, round trip, all write/open/close/rename failures and retry");
    clean(); puts("Settings regression: all tests passed"); return 0;
}
