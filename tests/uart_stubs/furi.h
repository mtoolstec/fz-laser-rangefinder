#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct FuriStreamBuffer FuriStreamBuffer;

FuriStreamBuffer* furi_stream_buffer_alloc(size_t size, size_t trigger_level);
void furi_stream_buffer_free(FuriStreamBuffer* stream);
size_t furi_stream_buffer_send(
    FuriStreamBuffer* stream, const void* data, size_t size, uint32_t timeout);
size_t furi_stream_buffer_receive(
    FuriStreamBuffer* stream, void* data, size_t size, uint32_t timeout);
uint32_t furi_get_tick(void);
uint32_t furi_ms_to_ticks(uint32_t milliseconds);
void furi_delay_ms(uint32_t milliseconds);
