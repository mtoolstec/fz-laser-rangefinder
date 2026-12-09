#pragma once

/* Minimal host-only HAL surface used by firmware/drivers/accel_i2c.c. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    unsigned unused;
} FuriHalI2cBusHandle;

extern const FuriHalI2cBusHandle furi_hal_i2c_handle_external;

void furi_hal_i2c_acquire(const FuriHalI2cBusHandle* handle);
void furi_hal_i2c_release(const FuriHalI2cBusHandle* handle);
bool furi_hal_i2c_read_reg_8(
    const FuriHalI2cBusHandle* handle,
    uint8_t address,
    uint8_t reg,
    uint8_t* value,
    uint32_t timeout);
bool furi_hal_i2c_write_reg_8(
    const FuriHalI2cBusHandle* handle,
    uint8_t address,
    uint8_t reg,
    uint8_t value,
    uint32_t timeout);
bool furi_hal_i2c_read_mem(
    const FuriHalI2cBusHandle* handle,
    uint8_t address,
    uint8_t reg,
    uint8_t* data,
    size_t size,
    uint32_t timeout);
