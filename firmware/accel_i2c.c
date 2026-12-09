#include "accel_i2c.h"

#include <furi_hal_i2c.h>
#include <math.h>
#include <string.h>

/* Furi HAL 使用包含读写位位置的地址，七位0x18须左移。 */
#define ACCEL_ADDRESS        (0x18U << 1U)
#define ACCEL_TIMEOUT_MS     5U
#define ACCEL_REG_WHO_AM_I   0x0FU
#define ACCEL_REG_CTRL1      0x20U
#define ACCEL_REG_CTRL4      0x23U
#define ACCEL_REG_STATUS     0x27U
#define ACCEL_REG_OUT_X_L    0x28U
#define ACCEL_AUTO_INCREMENT 0x80U
#define ACCEL_STATUS_ZYXDA   0x08U
#define ACCEL_RAD_TO_DEG     57.29577951308232f

static const FuriHalI2cBusHandle* const accel_bus = &furi_hal_i2c_handle_external;

/* 显式符号扩展，避免负数右移及超范围无符号转有符号的实现相关行为。 */
static int16_t accel_decode_raw(const uint8_t* bytes) {
    const uint16_t word = (uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8U);
    const int32_t counts = (int32_t)(word >> 4U);
    return (int16_t)((counts & 0x0800) ? counts - 4096 : counts);
}

bool accel_i2c_init(AccelI2c* accel, bool allow_sc7a20_candidate) {
    if(!accel) return false;
    /* Do not lose ownership after a failed sleep/re-probe: stop the known
     * device first, retaining identified so callers can retry on bus failure. */
    if(accel->identified && !accel_i2c_deinit(accel)) return false;
    memset(accel, 0, sizeof(*accel));

    uint8_t who = 0;
    uint8_t ctrl1 = 0;
    uint8_t ctrl4 = 0;
    furi_hal_i2c_acquire(accel_bus);
    bool ok = furi_hal_i2c_read_reg_8(
        accel_bus, ACCEL_ADDRESS, ACCEL_REG_WHO_AM_I, &who, ACCEL_TIMEOUT_MS);
    accel->who_am_i = who;
    ok = ok && ((who == 0x33U) || (allow_sc7a20_candidate && who == 0x11U));
    accel->identified = ok;

    /* 识别之后先停采样，再设输出格式，最后以50 Hz启动，避免切换中的数据。 */
    if(ok) {
        ok = furi_hal_i2c_write_reg_8(
            accel_bus, ACCEL_ADDRESS, ACCEL_REG_CTRL1, 0x00U, ACCEL_TIMEOUT_MS);
    }
    if(ok) {
        ok = furi_hal_i2c_write_reg_8(
            accel_bus, ACCEL_ADDRESS, ACCEL_REG_CTRL4, 0x88U, ACCEL_TIMEOUT_MS);
    }
    if(ok) {
        ok = furi_hal_i2c_write_reg_8(
            accel_bus, ACCEL_ADDRESS, ACCEL_REG_CTRL1, 0x47U, ACCEL_TIMEOUT_MS);
    }
    if(ok) {
        ok = furi_hal_i2c_read_reg_8(
            accel_bus, ACCEL_ADDRESS, ACCEL_REG_CTRL1, &ctrl1, ACCEL_TIMEOUT_MS);
    }
    if(ok) {
        ok = furi_hal_i2c_read_reg_8(
            accel_bus, ACCEL_ADDRESS, ACCEL_REG_CTRL4, &ctrl4, ACCEL_TIMEOUT_MS);
    }
    furi_hal_i2c_release(accel_bus);
    accel->initialized = ok && ctrl1 == 0x47U && ctrl4 == 0x88U;
    if(!accel->initialized) accel_i2c_deinit(accel);
    return accel->initialized;
}

bool accel_i2c_deinit(AccelI2c* accel) {
    if(!accel) return false;
    accel->initialized = false;
    if(!accel->identified) return true;

    uint8_t ctrl1 = 0xFFU;
    furi_hal_i2c_acquire(accel_bus);
    bool ok = furi_hal_i2c_write_reg_8(
        accel_bus, ACCEL_ADDRESS, ACCEL_REG_CTRL1, 0x00U, ACCEL_TIMEOUT_MS);
    if(ok) {
        ok = furi_hal_i2c_read_reg_8(
            accel_bus, ACCEL_ADDRESS, ACCEL_REG_CTRL1, &ctrl1, ACCEL_TIMEOUT_MS);
    }
    furi_hal_i2c_release(accel_bus);
    ok = ok && ctrl1 == 0x00U;
    if(ok) accel->identified = false;
    return ok;
}

bool accel_i2c_read(AccelI2c* accel, AccelI2cSample* sample) {
    if(!accel || !sample || !accel->initialized) return false;

    uint8_t status = 0;
    uint8_t bytes[6];
    furi_hal_i2c_acquire(accel_bus);
    bool ok = furi_hal_i2c_read_reg_8(
        accel_bus, ACCEL_ADDRESS, ACCEL_REG_STATUS, &status, ACCEL_TIMEOUT_MS);
    if(ok && (status & ACCEL_STATUS_ZYXDA)) {
        ok = furi_hal_i2c_read_mem(
            accel_bus,
            ACCEL_ADDRESS,
            ACCEL_REG_OUT_X_L | ACCEL_AUTO_INCREMENT,
            bytes,
            sizeof(bytes),
            ACCEL_TIMEOUT_MS);
    } else {
        ok = false;
    }
    furi_hal_i2c_release(accel_bus);
    if(!ok) return false;

    const int16_t raw[3] = {
        accel_decode_raw(bytes), accel_decode_raw(bytes + 2), accel_decode_raw(bytes + 4)};
    if(raw[0] == 0 && raw[1] == 0 && raw[2] == 0) return false;

    /* 先计算候选窗口，零向量时不改变既有窗口及输出。 */
    const uint8_t slot = accel->next_sample;
    const uint8_t count = accel->sample_count < ACCEL_I2C_AVERAGE_SAMPLES ?
                              accel->sample_count + 1U :
                              ACCEL_I2C_AVERAGE_SAMPLES;
    int32_t sums[3];
    for(uint8_t axis = 0; axis < 3U; ++axis) {
        sums[axis] = accel->sums[axis] + raw[axis] - accel->history[slot][axis];
    }
    if(sums[0] == 0 && sums[1] == 0 && sums[2] == 0) return false;

    const float scale = 0.001f / (float)count;
    AccelI2cSample result = {
        .raw_x = raw[0],
        .raw_y = raw[1],
        .raw_z = raw[2],
        .x_g = (float)sums[0] * scale,
        .y_g = (float)sums[1] * scale,
        .z_g = (float)sums[2] * scale,
    };
    result.pitch_deg = atan2f(-result.x_g, hypotf(result.y_g, result.z_g)) * ACCEL_RAD_TO_DEG;
    result.roll_deg = atan2f(result.y_g, result.z_g) * ACCEL_RAD_TO_DEG;

    for(uint8_t axis = 0; axis < 3U; ++axis) {
        accel->sums[axis] = sums[axis];
        accel->history[slot][axis] = raw[axis];
    }
    accel->sample_count = count;
    accel->next_sample = (slot + 1U) % ACCEL_I2C_AVERAGE_SAMPLES;
    *sample = result;
    return true;
}
