/* Host-only runtime regression; mock UART, no USB/ufbt/device dependencies.
 * cc -std=c11 -Wall -Wextra -Werror -pedantic -Itests/uart_stubs -Ifirmware \
 *   tests/test_laser_runtime.c firmware/drivers/lrf_laser.c -o /tmp/test_laser_runtime
 * /tmp/test_laser_runtime
 */
#include "drivers/lrf_laser.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#error "Laser runtime regression requires assertions enabled"
#endif

struct FuriHalSerialHandle { unsigned unused; };
struct FuriStreamBuffer { unsigned unused; };
static struct FuriHalSerialHandle serial;
static struct FuriStreamBuffer stream;

typedef enum { Sync, Hardware, Software, Voltage, Status, Preview } Command;
static Command commands[32];
static size_t command_count;
static unsigned holds, opens, closes, releases;
static bool fail_open, owned;
static uint32_t last_baud;
static ZbUart* owner;

/* Two ticks/ms catches accidentally comparing elapsed ticks against raw ms. */
uint32_t furi_ms_to_ticks(uint32_t ms) { return ms * 2U; }

void zb_uart_hold_sleep(void) {
    assert(!owned);
    ++holds;
}

bool zb_uart_open(ZbUart* uart, uint32_t baud) {
    assert(!owned && uart->serial == NULL && uart->rx == NULL);
    ++opens;
    last_baud = baud;
    if(fail_open) return false;
    owned = true;
    owner = uart;
    uart->serial = &serial;
    uart->rx = &stream;
    return true;
}

void zb_uart_close(ZbUart* uart) {
    ++closes;
    if(!uart->serial) return;
    assert(owned && owner == uart && uart->rx == &stream);
    owned = false;
    owner = NULL;
    uart->serial = NULL;
    uart->rx = NULL;
    ++releases;
}

static void record(ZbUart* uart, Command command) {
    assert(owned && owner == uart && uart->serial == &serial);
    assert(command_count < sizeof(commands) / sizeof(commands[0]));
    commands[command_count++] = command;
}

void zb_uart_sync(ZbUart* uart) { record(uart, Sync); }
void zb_uart_read_hardware(ZbUart* uart) { record(uart, Hardware); }
void zb_uart_read_software(ZbUart* uart) { record(uart, Software); }
void zb_uart_read_voltage(ZbUart* uart) { record(uart, Voltage); }
void zb_uart_read_status(ZbUart* uart) { record(uart, Status); }
void zb_uart_measure_mode(ZbUart* uart, ZbMeasureMode mode) {
    assert(mode == ZbMeasureContAuto);
    record(uart, Preview);
}

static void initialize(LrfLaser* laser) {
    assert(!owned);
    holds = opens = closes = releases = 0;
    command_count = 0;
    fail_open = false;
    owner = NULL;
    memset(laser, 0xA5, sizeof(*laser));
    lrf_laser_init(laser);
    const ZbUart empty = {0};
    assert(memcmp(&laser->uart, &empty, sizeof(empty)) == 0);
    assert(laser->phase == LrfLaserOff && !laser->synced);
    assert(laser->probe_stage == 0 && laser->started == 0 && laser->last_probe == 0);
    assert(holds == 1 && opens == 0 && closes == 0);
}

static uint32_t after(uint32_t start, uint32_t ms) {
    return start + furi_ms_to_ticks(ms);
}

static void tick_count(LrfLaser* laser, uint32_t now, bool busy, bool ready, size_t count) {
    assert(lrf_laser_tick(laser, now, busy) == ready);
    assert(command_count == count);
}

static void test_boundaries(uint32_t start) {
    LrfLaser laser;
    initialize(&laser);
    tick_count(&laser, start, false, false, 0);
    assert(lrf_laser_wake(&laser, 9600, start));
    assert(laser.phase == LrfLaserStarting && laser.started == start);
    assert(!laser.synced && !laser.probe_stage && !laser.last_probe);
    assert(opens == 1 && last_baud == 9600);
    tick_count(&laser, start, false, false, 0);
    tick_count(&laser, after(start, 150) - 1U, false, false, 0);
    tick_count(&laser, after(start, 150), false, false, 1);
    assert(commands[0] == Sync && laser.synced);
    tick_count(&laser, after(start, 150), false, false, 1);
    tick_count(&laser, after(start, 400) - 1U, false, false, 1);
    assert(laser.phase == LrfLaserStarting);
    tick_count(&laser, after(start, 400), false, true, 2);
    assert(laser.phase == LrfLaserReady && commands[1] == Hardware);
    assert(!lrf_laser_start_preview(&laser, after(start, 400), ZbMeasureContAuto));
    assert(!lrf_laser_start_preview(&laser, after(start, 480), ZbMeasureContAuto));
    tick_count(&laser, after(start, 400), false, false, 2);
    tick_count(&laser, after(start, 480) - 1U, false, false, 2);
    tick_count(&laser, after(start, 480), false, false, 3);
    assert(commands[2] == Software);
    tick_count(&laser, after(start, 560) - 1U, false, false, 3);
    tick_count(&laser, after(start, 560), false, false, 4);
    assert(commands[3] == Voltage);
    tick_count(&laser, after(start, 640) - 1U, false, false, 4);
    tick_count(&laser, after(start, 640), false, false, 5);
    assert(commands[4] == Status && laser.probe_stage == 0);
    assert(!lrf_laser_start_preview(&laser, after(start, 720) - 1U, ZbMeasureContAuto));
    assert(lrf_laser_start_preview(&laser, after(start, 720), ZbMeasureContAuto));
    assert(command_count == 6 && commands[5] == Preview);
    tick_count(&laser, after(start, 10000), false, false, 6);
    lrf_laser_sleep(&laser);
    assert(!lrf_laser_start_preview(&laser, after(start, 10100), ZbMeasureContAuto));
    assert(releases == 1 && !owned && laser.phase == LrfLaserOff);
}

static void test_busy_and_late_ticks(void) {
    LrfLaser laser;
    initialize(&laser);
    assert(lrf_laser_wake(&laser, 115200, 0));
    tick_count(&laser, after(0, 150), true, false, 1);
    tick_count(&laser, after(0, 400), true, true, 1);
    assert(laser.phase == LrfLaserReady && laser.probe_stage == 1);
    tick_count(&laser, after(0, 1000), true, false, 1);
    tick_count(&laser, after(0, 1000), false, false, 2);
    assert(commands[1] == Hardware);
    tick_count(&laser, after(0, 1080), true, false, 2);
    tick_count(&laser, after(0, 2000), false, false, 3);
    assert(commands[2] == Software && laser.probe_stage == 3);
    /* Missed intervals do not trigger a burst, even on another tick at same time. */
    tick_count(&laser, after(0, 2000), false, false, 3);
    tick_count(&laser, after(0, 2080) - 1U, false, false, 3);
    tick_count(&laser, after(0, 2080), false, false, 4);
    tick_count(&laser, after(0, 2160), false, false, 5);
    assert(commands[3] == Voltage && commands[4] == Status);
    lrf_laser_sleep(&laser);

    initialize(&laser);
    assert(lrf_laser_wake(&laser, 9600, 0));
    /* A delayed first tick may sync and send one probe, reporting ready once. */
    tick_count(&laser, after(0, 5000), false, true, 2);
    assert(commands[0] == Sync && commands[1] == Hardware);
    tick_count(&laser, after(0, 5000), false, false, 2);
    lrf_laser_sleep(&laser);
}

static void test_sleep_and_failure(void) {
    LrfLaser laser;
    initialize(&laser);
    assert(lrf_laser_wake(&laser, 9600, 20));
    tick_count(&laser, after(20, 400), false, true, 2);
    lrf_laser_sleep(&laser);
    assert(laser.phase == LrfLaserOff && !laser.synced && !laser.probe_stage);
    assert(laser.started == 0 && laser.last_probe == 0 && releases == 1);
    tick_count(&laser, UINT32_MAX, false, false, 2);
    lrf_laser_sleep(&laser);
    assert(releases == 1);
    tick_count(&laser, 0, false, false, 2);

    initialize(&laser);
    fail_open = true;
    assert(!lrf_laser_wake(&laser, 9600, 70));
    assert(laser.phase == LrfLaserUnavailable && !laser.synced && !laser.probe_stage);
    tick_count(&laser, after(70, 150), false, false, 0);
    tick_count(&laser, after(70, 400), false, false, 0);
    tick_count(&laser, UINT32_MAX, false, false, 0);
    lrf_laser_sleep(&laser);
    assert(laser.phase == LrfLaserOff && !owned && releases == 0);
    fail_open = false;
    assert(lrf_laser_wake(&laser, 115200, 100));
    tick_count(&laser, after(100, 150), false, false, 1);
    assert(commands[0] == Sync && opens == 2 && last_baud == 115200);
    lrf_laser_sleep(&laser);
}

static void test_reentry(void) {
    LrfLaser laser;
    initialize(&laser);
    assert(lrf_laser_wake(&laser, 9600, 0));
    /* Re-enter while starting; mock rejects open on an already owned UART. */
    assert(lrf_laser_wake(&laser, 115200, 100));
    assert(opens == 2 && releases == 1 && last_baud == 115200);
    tick_count(&laser, after(100, 150) - 1U, false, false, 0);
    tick_count(&laser, after(100, 400), false, true, 2);
    assert(laser.probe_stage == 2);
    /* Re-enter after ready and a partial probe sequence; timers restart. */
    assert(lrf_laser_wake(&laser, 9600, 1000));
    assert(opens == 3 && releases == 2 && laser.phase == LrfLaserStarting);
    assert(!laser.synced && !laser.probe_stage && !laser.last_probe);
    tick_count(&laser, after(1000, 150) - 1U, false, false, 2);
    tick_count(&laser, after(1000, 150), false, false, 3);
    assert(commands[2] == Sync);
    tick_count(&laser, after(1000, 400), false, true, 4);
    assert(commands[3] == Hardware);
    /* Failed re-entry releases the previous session and permits no queries. */
    fail_open = true;
    assert(!lrf_laser_wake(&laser, 9600, 2000));
    assert(releases == 3 && !owned && laser.phase == LrfLaserUnavailable);
    tick_count(&laser, after(2000, 5000), false, false, 4);
    lrf_laser_sleep(&laser);
    assert(releases == 3);
}

int main(void) {
    test_boundaries(0);
    test_boundaries(12345);
    test_boundaries(UINT32_MAX - 200U); /* startup crosses wrap */
    test_boundaries(UINT32_MAX - 799U); /* ready at zero: first probe still due */
    test_boundaries(UINT32_MAX - 850U); /* probes cross wrap */
    puts("PASS exact timing boundaries, conversion, startup/probe tick wraparound");
    test_busy_and_late_ticks();
    puts("PASS busy probe deferral, delayed ticks, one probe per tick, ready once");
    test_sleep_and_failure();
    puts("PASS zero initialization, sleep cancellation, failure without transactions, retry");
    test_reentry();
    puts("PASS repeated wake closes ownership and resets startup/probe state");
    puts("Laser runtime regression: all tests passed");
    return 0;
}
