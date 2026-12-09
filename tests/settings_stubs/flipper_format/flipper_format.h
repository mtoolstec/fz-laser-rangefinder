#pragma once
#include <storage/storage.h>
typedef struct FuriString { char text[64]; } FuriString;
typedef struct FlipperFormat FlipperFormat;
FuriString* furi_string_alloc(void);
void furi_string_free(FuriString* value);
int furi_string_cmp_str(const FuriString* value, const char* text);
FlipperFormat* flipper_format_file_alloc(Storage* storage);
void flipper_format_free(FlipperFormat* ff);
bool flipper_format_file_open_existing(FlipperFormat* ff, const char* path);
bool flipper_format_file_open_always(FlipperFormat* ff, const char* path);
bool flipper_format_file_close(FlipperFormat* ff);
bool flipper_format_rewind(FlipperFormat* ff);
bool flipper_format_read_header(FlipperFormat* ff, FuriString* header, uint32_t* version);
bool flipper_format_read_uint32(FlipperFormat* ff, const char* key, uint32_t* value, size_t count);
bool flipper_format_read_float(FlipperFormat* ff, const char* key, float* value, size_t count);
bool flipper_format_write_header_cstr(FlipperFormat* ff, const char* header, uint32_t version);
bool flipper_format_write_uint32(FlipperFormat* ff, const char* key, const uint32_t* value, size_t count);
bool flipper_format_write_float(FlipperFormat* ff, const char* key, const float* value, size_t count);
