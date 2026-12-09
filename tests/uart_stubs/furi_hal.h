#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct FuriHalSerialHandle FuriHalSerialHandle;
typedef struct {
    unsigned pin;
} GpioPin;
extern const GpioPin gpio_ibutton;

typedef enum { FuriHalSerialIdUsart } FuriHalSerialId;
typedef enum {
    FuriHalSerialRxEventData = 1U << 0,
    FuriHalSerialRxEventFrameError = 1U << 1,
    FuriHalSerialRxEventNoiseError = 1U << 2,
    FuriHalSerialRxEventOverrunError = 1U << 3,
    FuriHalSerialRxEventParityError = 1U << 4,
} FuriHalSerialRxEvent;
typedef void (*FuriHalSerialAsyncRxCallback)(
    FuriHalSerialHandle* handle, FuriHalSerialRxEvent event, void* context);
typedef enum { GpioModeOutputPushPull } GpioMode;
typedef enum { GpioPullNo } GpioPull;
typedef enum { GpioSpeedLow } GpioSpeed;

FuriHalSerialHandle* furi_hal_serial_control_acquire(FuriHalSerialId id);
void furi_hal_serial_control_release(FuriHalSerialHandle* handle);
void furi_hal_serial_init(FuriHalSerialHandle* handle, uint32_t baud);
void furi_hal_serial_deinit(FuriHalSerialHandle* handle);
void furi_hal_serial_async_rx_start(
    FuriHalSerialHandle* handle, FuriHalSerialAsyncRxCallback callback,
    void* context, bool report_errors);
void furi_hal_serial_async_rx_stop(FuriHalSerialHandle* handle);
uint8_t furi_hal_serial_async_rx(FuriHalSerialHandle* handle);
void furi_hal_serial_tx(FuriHalSerialHandle* handle, const uint8_t* data, size_t size);
void furi_hal_serial_tx_wait_complete(FuriHalSerialHandle* handle);
void furi_hal_gpio_write(const GpioPin* pin, bool value);
void furi_hal_gpio_init(const GpioPin* pin, GpioMode mode, GpioPull pull, GpioSpeed speed);
