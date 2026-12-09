/* Host-only regression: links the real UART and protocol implementations.
 * cc -std=c11 -Wall -Wextra -Werror -pedantic -Itests/uart_stubs -Ifirmware \
 *   tests/test_uart_lifecycle.c firmware/drivers/zb_lm1a_uart.c firmware/drivers/zb_lm1a_protocol.c \
 *   -o /tmp/test_uart_lifecycle
 * /tmp/test_uart_lifecycle
 */
#include "drivers/zb_lm1a_uart.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#error "Lifecycle regression requires assertions enabled"
#endif

struct FuriHalSerialHandle { unsigned unused; };
struct FuriStreamBuffer { unsigned unused; };
const GpioPin gpio_ibutton = {1};
static FuriHalSerialHandle serial;
static FuriStreamBuffer stream;

typedef enum {
    Acquire, Allocate, SerialInit, RxStart, GpioLow, GpioInit, GpioHigh,
    TxStop, TxAimOff, TxWait, Delay, RxStop, SerialDeinit, Release, Free,
} Event;
static Event script[128];
static size_t script_count, script_next;
static bool acquire_fails, acquired, allocated, initialized, receiving, tx_pending;
static bool pwren, output_mode, output_latch;
static unsigned acquire_calls, release_calls, alloc_calls, free_calls;
static uint32_t expected_baud;
static ZbUart* expected_context;

static void expect(Event event) {
    assert(script_count < sizeof(script) / sizeof(script[0]));
    script[script_count++] = event;
}

static Event take(void) {
    assert(script_next < script_count);
    return script[script_next++];
}

static void check(Event event) {
    Event actual = take();
    if(actual != event) {
        fprintf(stderr, "event %zu: expected %d, received %d\n",
                script_next - 1, (int)actual, (int)event);
        assert(actual == event);
    }
}

static void done(void) {
    assert(script_next == script_count);
    assert(!acquired && !allocated && !initialized && !receiving && !tx_pending);
    assert(!pwren);
    assert(release_calls == alloc_calls && free_calls == alloc_calls);
}

static void reset_mock(void) {
    assert(!acquired && !allocated && !initialized && !receiving && !tx_pending);
    script_count = script_next = 0;
    acquire_calls = release_calls = alloc_calls = free_calls = 0;
    acquire_fails = false;
    pwren = output_mode = output_latch = false;
    expected_context = NULL;
}

FuriHalSerialHandle* furi_hal_serial_control_acquire(FuriHalSerialId id) {
    check(Acquire);
    assert(id == FuriHalSerialIdUsart && !acquired);
    ++acquire_calls;
    if(acquire_fails) return NULL;
    acquired = true;
    return &serial;
}

void furi_hal_serial_control_release(FuriHalSerialHandle* handle) {
    check(Release);
    assert(handle == &serial && acquired && !initialized && !receiving);
    assert(!pwren && !tx_pending);
    acquired = false;
    ++release_calls;
}

FuriStreamBuffer* furi_stream_buffer_alloc(size_t size, size_t trigger_level) {
    check(Allocate);
    assert(acquired && !allocated && size == 512 && trigger_level == 1);
    allocated = true;
    ++alloc_calls;
    return &stream;
}

void furi_stream_buffer_free(FuriStreamBuffer* buffer) {
    check(Free);
    assert(buffer == &stream && allocated && !receiving && !acquired);
    allocated = false;
    ++free_calls;
}

void furi_hal_serial_init(FuriHalSerialHandle* handle, uint32_t baud) {
    check(SerialInit);
    assert(handle == &serial && acquired && allocated && !initialized);
    assert(baud == expected_baud);
    initialized = true;
}

void furi_hal_serial_deinit(FuriHalSerialHandle* handle) {
    check(SerialDeinit);
    assert(handle == &serial && acquired && initialized && !receiving);
    assert(!pwren && !tx_pending);
    initialized = false;
}

void furi_hal_serial_async_rx_start(
    FuriHalSerialHandle* handle, FuriHalSerialAsyncRxCallback callback,
    void* context, bool report_errors) {
    check(RxStart);
    assert(handle == &serial && initialized && allocated && !receiving);
    assert(callback != NULL && context == expected_context && report_errors);
    receiving = true;
}

void furi_hal_serial_async_rx_stop(FuriHalSerialHandle* handle) {
    check(RxStop);
    assert(handle == &serial && acquired && receiving && !pwren && !tx_pending);
    receiving = false;
}

void furi_hal_gpio_write(const GpioPin* pin, bool value) {
    check(value ? GpioHigh : GpioLow);
    assert(pin == &gpio_ibutton && !tx_pending);
    output_latch = value;
    if(value) {
        assert(output_mode && acquired && initialized && allocated && receiving);
    }
    pwren = output_mode && value;
}

void furi_hal_gpio_init(const GpioPin* pin, GpioMode mode, GpioPull pull, GpioSpeed speed) {
    check(GpioInit);
    assert(pin == &gpio_ibutton && mode == GpioModeOutputPushPull);
    assert(pull == GpioPullNo && speed == GpioSpeedLow);
    /* The latch must already be low before enabling the output driver. */
    assert(!output_latch);
    output_mode = true;
    pwren = output_latch;
}

void furi_hal_serial_tx(FuriHalSerialHandle* handle, const uint8_t* data, size_t size) {
    /* Literal bytes provide an independent oracle for the real protocol encoder. */
    static const uint8_t stop[] = {0x58};
    static const uint8_t aim_off[] = {0xAA, 0x00, 0x01, 0xBE, 0x00, 0x01, 0x00, 0x00, 0xC0};
    assert(handle == &serial && acquired && initialized && receiving && pwren);
    assert(!tx_pending && data != NULL);
    Event event = take();
    if(event == TxStop) {
        assert(size == sizeof(stop) && memcmp(data, stop, size) == 0);
    } else {
        assert(event == TxAimOff);
        assert(size == sizeof(aim_off) && memcmp(data, aim_off, size) == 0);
    }
    tx_pending = true;
}

void furi_hal_serial_tx_wait_complete(FuriHalSerialHandle* handle) {
    check(TxWait);
    assert(handle == &serial && tx_pending && pwren);
    tx_pending = false;
}

void furi_delay_ms(uint32_t milliseconds) {
    check(Delay);
    assert(milliseconds == 30 && pwren && !tx_pending);
}

/* Required by the linked RX/poll code; lifecycle tests never consume RX data. */
uint8_t furi_hal_serial_async_rx(FuriHalSerialHandle* handle) {
    (void)handle;
    assert(!"unexpected RX read");
    return 0;
}
size_t furi_stream_buffer_send(
    FuriStreamBuffer* buffer, const void* data, size_t size, uint32_t timeout) {
    (void)buffer; (void)data; (void)size; (void)timeout;
    assert(!"unexpected stream send");
    return 0;
}
size_t furi_stream_buffer_receive(
    FuriStreamBuffer* buffer, void* data, size_t size, uint32_t timeout) {
    (void)buffer; (void)data; (void)size; (void)timeout;
    assert(!"unexpected stream receive");
    return 0;
}
uint32_t furi_get_tick(void) { return 0; }
uint32_t furi_ms_to_ticks(uint32_t milliseconds) { return milliseconds; }

static void expect_hold_sleep(void) {
    expect(GpioLow);
    expect(GpioInit);
    expect(GpioLow);
}

static void expect_open(ZbUart* uart, uint32_t baud) {
    expected_context = uart;
    expected_baud = baud;
    expect(Acquire);
    expect(Allocate);
    expect(SerialInit);
    expect(RxStart);
    expect_hold_sleep();
    expect(GpioHigh);
}

static void expect_close(void) {
    expect(TxStop);
    expect(TxWait);
    expect(TxAimOff);
    expect(TxWait);
    expect(Delay);
    expect(GpioLow);
    expect(RxStop);
    expect(SerialDeinit);
    expect(Release);
    expect(Free);
}

static void assert_opened(const ZbUart* uart) {
    const ZbParser empty = {0};
    assert(uart->serial == &serial && uart->rx == &stream);
    assert(pwren && output_mode && acquired && allocated && initialized && receiving);
    assert(memcmp(&uart->parser, &empty, sizeof(empty)) == 0);
    assert(uart->rx_bytes == 0 && uart->dropped == 0 && uart->uart_errors == 0);
    assert(uart->tx_bytes == 0 && uart->last_rx_tick == 0);
    assert(script_next == script_count);
}

static void test_hold_sleep_without_uart(void) {
    reset_mock();
    /* Start with a high latch to catch mode-before-low regressions. */
    output_latch = true;
    expect_hold_sleep();
    zb_uart_hold_sleep();
    assert(output_mode && !output_latch && !pwren && acquire_calls == 0);
    expect_hold_sleep();
    zb_uart_hold_sleep();
    done();
    puts("PASS hold_sleep: low before output, no UART acquisition");
}

static void test_acquire_failure_and_retry(void) {
    reset_mock();
    ZbUart uart;
    memset(&uart, 0xA5, sizeof(uart));
    acquire_fails = true;
    expect(Acquire);
    assert(!zb_uart_open(&uart, 9600));
    assert(uart.serial == NULL && uart.rx == NULL && !pwren);
    assert(!output_mode && !output_latch && acquire_calls == 1 && alloc_calls == 0);
    /* No commands, GPIO operations, or resource releases are allowed here. */
    zb_uart_close(&uart);
    zb_uart_close(&uart);
    done();
    acquire_fails = false;
    expect_open(&uart, 9600);
    assert(zb_uart_open(&uart, 9600));
    assert_opened(&uart);
    expect_close();
    zb_uart_close(&uart);
    assert(uart.serial == NULL && uart.tx_bytes == 10);
    done();
    assert(acquire_calls == 2 && release_calls == 1 && free_calls == 1);
    puts("PASS acquire failure: no PWREN enable, close harmless, retry succeeds");
}

static void test_repeated_open_close(void) {
    reset_mock();
    ZbUart uart;
    memset(&uart, 0xA5, sizeof(uart));
    for(unsigned cycle = 0; cycle < 2; ++cycle) {
        uint32_t baud = cycle ? 115200 : 9600;
        expect_open(&uart, baud);
        assert(zb_uart_open(&uart, baud));
        assert_opened(&uart);
        /* A subsequent open must also discard stale parser and diagnostics. */
        uart.parser.used = 2;
        uart.parser.frames = 7;
        uart.rx_bytes = 12;
        uart.dropped = 3;
        uart.uart_errors = 4;
        uart.last_rx_tick = 99;
        expect_close();
        zb_uart_close(&uart);
        assert(uart.serial == NULL && uart.tx_bytes == 10);
        assert(output_mode && !output_latch);
        done();
        /* No scripted calls remain: any second release/free/command fails. */
        zb_uart_close(&uart);
        done();
        assert(acquire_calls == cycle + 1 && release_calls == cycle + 1);
        assert(alloc_calls == cycle + 1 && free_calls == cycle + 1);
    }
    puts("PASS lifecycle x2: open high; stop + aim-off completed before low; resources released once");
}

int main(void) {
    test_hold_sleep_without_uart();
    test_acquire_failure_and_retry();
    test_repeated_open_close();
    puts("UART lifecycle regression: all tests passed");
    return 0;
}
