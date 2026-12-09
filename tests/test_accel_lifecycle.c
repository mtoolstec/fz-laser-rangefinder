/* Host-only lifecycle tests. No SDK, device, USB or ufbt required.
 * cc -std=c11 -Wall -Wextra -Werror -pedantic -Itests/stubs -Ifirmware \
 *   tests/test_accel_lifecycle.c firmware/accel_i2c.c -lm -o /tmp/test_accel_lifecycle
 * /tmp/test_accel_lifecycle
 */
#include "accel_i2c.h"
#include <furi_hal_i2c.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

const FuriHalI2cBusHandle furi_hal_i2c_handle_external = {0};

typedef struct {
    char kind;
    uint8_t reg;
    uint8_t value;
    bool ok;
} Transaction;

static Transaction script[64];
static size_t script_count, script_next;
static unsigned acquires, releases;
static bool locked;
static uint8_t hardware_ctrl1;

static void reset_mock(void) {
    assert(!locked);
    script_count = script_next = 0;
    acquires = releases = 0;
    hardware_ctrl1 = 0;
}

static void expect(char kind, uint8_t reg, uint8_t value, bool ok) {
    assert(script_count < sizeof(script) / sizeof(script[0]));
    script[script_count++] = (Transaction){kind, reg, value, ok};
}

static Transaction take(
    const FuriHalI2cBusHandle* handle, uint8_t address, uint8_t reg,
    uint32_t timeout, char kind) {
    assert(handle == &furi_hal_i2c_handle_external);
    assert(locked && address == 0x30 && timeout == 5);
    assert(script_next < script_count);
    Transaction op = script[script_next++];
    assert(op.kind == kind && op.reg == reg);
    return op;
}

static void done(unsigned expected_acquires) {
    assert(script_next == script_count);
    assert(!locked && acquires == expected_acquires && releases == acquires);
}

void furi_hal_i2c_acquire(const FuriHalI2cBusHandle* handle) {
    assert(handle == &furi_hal_i2c_handle_external && !locked);
    locked = true;
    ++acquires;
}

void furi_hal_i2c_release(const FuriHalI2cBusHandle* handle) {
    assert(handle == &furi_hal_i2c_handle_external && locked);
    locked = false;
    ++releases;
}

bool furi_hal_i2c_read_reg_8(
    const FuriHalI2cBusHandle* handle, uint8_t address, uint8_t reg,
    uint8_t* value, uint32_t timeout) {
    Transaction op = take(handle, address, reg, timeout, 'R');
    if(op.ok) *value = op.value;
    return op.ok;
}

bool furi_hal_i2c_write_reg_8(
    const FuriHalI2cBusHandle* handle, uint8_t address, uint8_t reg,
    uint8_t value, uint32_t timeout) {
    Transaction op = take(handle, address, reg, timeout, 'W');
    assert(op.value == value);
    if(op.ok && reg == 0x20) hardware_ctrl1 = value;
    return op.ok;
}

bool furi_hal_i2c_read_mem(
    const FuriHalI2cBusHandle* handle, uint8_t address, uint8_t reg,
    uint8_t* data, size_t size, uint32_t timeout) {
    Transaction op = take(handle, address, reg, timeout, 'M');
    assert(size == 6);
    /* X=0, Y=0, Z=1000 mg, 12-bit left aligned. */
    const uint8_t sample[6] = {0, 0, 0, 0, 0x80, 0x3e};
    if(op.ok) memcpy(data, sample, sizeof(sample));
    return op.ok;
}

static void expect_sleep(void) {
    expect('W', 0x20, 0, true);
    expect('R', 0x20, 0, true);
}

static void expect_init(uint8_t who) {
    expect('R', 0x0f, who, true);
    expect('W', 0x20, 0, true);
    expect('W', 0x23, 0x88, true);
    expect('W', 0x20, 0x47, true);
    expect('R', 0x20, 0x47, true);
    expect('R', 0x23, 0x88, true);
}

static void assert_read_rejected(AccelI2c* accel) {
    AccelI2cSample sample, original;
    memset(&sample, 0xa5, sizeof(sample));
    memcpy(&original, &sample, sizeof(sample));
    size_t before = script_next;
    unsigned locks_before = acquires;
    assert(!accel_i2c_read(accel, &sample));
    assert(memcmp(&sample, &original, sizeof(sample)) == 0);
    assert(script_next == before && acquires == locks_before);
}

static void test_success_and_sleep(void) {
    for(unsigned candidate = 0; candidate < 2; ++candidate) {
        reset_mock();
        AccelI2c accel = {0};
        /* Stale filter data must be discarded on a fresh init. */
        accel.sample_count = 8;
        accel.sums[0] = 123;
        accel.history[0][0] = 123;
        expect_init(candidate ? 0x11 : 0x33);
        assert(accel_i2c_init(&accel, candidate != 0));
        assert(accel.initialized && accel.identified && accel.sample_count == 0);
        assert(accel.who_am_i == (candidate ? 0x11 : 0x33));
        expect('R', 0x27, 8, true);
        expect('M', 0xa8, 0, true);
        AccelI2cSample sample;
        assert(accel_i2c_read(&accel, &sample));
        assert(sample.raw_z == 1000 && accel.sample_count == 1);
        expect_sleep();
        assert(accel_i2c_deinit(&accel));
        assert(!accel.initialized && !accel.identified && hardware_ctrl1 == 0);
        assert_read_rejected(&accel);
        assert(accel_i2c_deinit(&accel)); /* idempotent, no bus access */
        done(3);
    }
}

static void test_unknown_or_missing_id(void) {
    const uint8_t ids[] = {0, 0xff, 0x11, 0x42};
    for(unsigned i = 0; i < sizeof(ids); ++i) {
        for(unsigned allowed = 0; allowed < 2; ++allowed) {
            if(ids[i] == 0x11 && allowed) continue;
            reset_mock();
            AccelI2c accel = {0};
            expect('R', 0x0f, ids[i], true);
            assert(!accel_i2c_init(&accel, allowed != 0));
            assert(!accel.identified && !accel.initialized);
            assert(accel_i2c_deinit(&accel));
            assert_read_rejected(&accel);
            done(1); /* Any register write fails the mock script. */
        }
    }
    reset_mock();
    AccelI2c accel = {0};
    expect('R', 0x0f, 0, false);
    assert(!accel_i2c_init(&accel, false));
    assert(!accel.identified);
    done(1);
}

static void test_each_init_transaction_failure(void) {
    const Transaction init[] = {
        {'R', 0x0f, 0x33, true}, {'W', 0x20, 0, true},
        {'W', 0x23, 0x88, true}, {'W', 0x20, 0x47, true},
        {'R', 0x20, 0x47, true}, {'R', 0x23, 0x88, true},
    };
    for(size_t fail = 0; fail < sizeof(init) / sizeof(init[0]); ++fail) {
        reset_mock();
        AccelI2c accel = {0};
        for(size_t i = 0; i <= fail; ++i)
            expect(init[i].kind, init[i].reg, init[i].value, i != fail);
        if(fail != 0) expect_sleep();
        assert(!accel_i2c_init(&accel, false));
        assert(!accel.initialized && !accel.identified && hardware_ctrl1 == 0);
        assert_read_rejected(&accel);
        done(fail ? 2 : 1);
    }
    /* Successful transfers with wrong configuration must also power down. */
    for(unsigned mismatch = 0; mismatch < 2; ++mismatch) {
        reset_mock();
        AccelI2c accel = {0};
        expect_init(0x33);
        script[mismatch ? 5 : 4].value = 0;
        expect_sleep();
        assert(!accel_i2c_init(&accel, false));
        assert(!accel.initialized && !accel.identified && hardware_ctrl1 == 0);
        done(2);
    }
}

static void test_sleep_failure_and_retry(void) {
    /* Modes: write failure, read failure, readback mismatch. */
    for(unsigned mode = 0; mode < 3; ++mode) {
        reset_mock();
        AccelI2c accel = {0};
        expect_init(0x33);
        assert(accel_i2c_init(&accel, false));
        expect('W', 0x20, 0, mode != 0);
        if(mode != 0) expect('R', 0x20, 0x47, mode != 1);
        assert(!accel_i2c_deinit(&accel));
        assert(!accel.initialized && accel.identified);
        assert_read_rejected(&accel);
        expect_sleep();
        assert(accel_i2c_deinit(&accel));
        assert(!accel.identified && hardware_ctrl1 == 0);
        assert_read_rejected(&accel);
        done(3);
    }
    /* Cleanup failure during init must retain ownership for a later retry. */
    reset_mock();
    AccelI2c accel = {0};
    expect_init(0x33);
    script[5].ok = false;
    expect('W', 0x20, 0, false);
    assert(!accel_i2c_init(&accel, false));
    assert(accel.identified && !accel.initialized && hardware_ctrl1 == 0x47);
    assert_read_rejected(&accel);
    expect_sleep();
    assert(accel_i2c_deinit(&accel));
    done(3);
}

static void test_reinit_preserves_sleep_ownership(void) {
    reset_mock();
    AccelI2c accel = {0};
    expect_init(0x33);
    assert(accel_i2c_init(&accel, false));
    expect('W', 0x20, 0, false);
    assert(!accel_i2c_deinit(&accel));
    assert(accel.identified && hardware_ctrl1 == 0x47);
    /* Reinit must retry sleep before probing, and retain ownership on failure. */
    expect('W', 0x20, 0, false);
    assert(!accel_i2c_init(&accel, false));
    assert(accel.identified && !accel.initialized && hardware_ctrl1 == 0x47);
    assert_read_rejected(&accel);
    done(3);
    /* Once sleep is confirmed, a failed WHO read cannot leave active sampling. */
    expect_sleep();
    expect('R', 0x0f, 0, false);
    assert(!accel_i2c_init(&accel, false));
    assert(!accel.identified && !accel.initialized && hardware_ctrl1 == 0);
    assert(accel_i2c_deinit(&accel));
    done(5);

    reset_mock();
    expect_init(0x33);
    assert(accel_i2c_init(&accel, false));
    accel.sample_count = 8;
    expect_sleep();
    expect_init(0x33);
    assert(accel_i2c_init(&accel, false));
    assert(accel.initialized && accel.identified && accel.sample_count == 0);
    expect_sleep();
    assert(accel_i2c_deinit(&accel));
    done(4);
}

int main(void) {
    reset_mock();
    assert(!accel_i2c_init(NULL, false));
    assert(!accel_i2c_deinit(NULL));
    assert_read_rejected(NULL);
    done(0);
    test_success_and_sleep();
    test_unknown_or_missing_id();
    test_each_init_transaction_failure();
    test_sleep_failure_and_retry();
    test_reinit_preserves_sleep_ownership();
    puts("accel lifecycle tests passed");
    return 0;
}
