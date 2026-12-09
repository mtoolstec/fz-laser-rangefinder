#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))
#define APP_DATA_PATH(name) "/app/" name
#define STORAGE_APP_DATA_PATH_PREFIX "/app"
#define RECORD_STORAGE "storage"
typedef struct Storage { unsigned unused; } Storage;
typedef enum { FSE_OK, FSE_INTERNAL } FS_Error;
void* furi_record_open(const char* name);
void furi_record_close(const char* name);
bool storage_simply_mkdir(Storage* storage, const char* path);
FS_Error storage_common_rename(Storage* storage, const char* source, const char* destination);
