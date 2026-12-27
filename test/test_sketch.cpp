// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// Host test of digikbd.ino with the vendored V-USB C code, against a simulated host
// that checks the data toggle, as host controllers do. The assembler half of V-USB
// is played by sim_ms(). It covers restarts of the host without a replug, and a host
// that stops collecting reports. It does not model the clock or the signals.

#include <stdio.h>
#include <string>
#include "../digikbd/digikbd.ino"

extern "C" {
volatile uint8_t PORTB, DDRB, PCMSK, GIMSK, GIFR, OSCCAL = 144, TCNT1;
uint32_t sim_now;
extern uchar usbRxBuf[], usbInputBufOffset;
extern volatile schar usbRxLen;
extern volatile uchar usbTxLen;
// By symbol name: the driver's own declarations of these do not fit here.
void sim_calibrate(void) __asm__("calibrateOscillator");
void sim_calibrate(void) {}
unsigned sim_crc_append(unsigned, uchar) __asm__("usbCrc16Append");
unsigned sim_crc_append(unsigned, uchar) { return 0; }
}

static bool in_reset, polling;       // the host's side
static uint8_t expect;               // the data PID wanted next on endpoint 1
static int toggle_errors, failures, checks;
static std::string typed;
static uint8_t key_down;

// Stops and restarts while loop() is busy typing are played by sim_ms().
static int stop_after;               // stop polling after this many reports
static int restart_in;               // then restart after this many ms
static bool restart_resets;          // with a bus reset
static uint32_t stop_time, done_time;   // when it stopped, and when loop() next returned

uint8_t sim_pinb(void) { return in_reset ? 0 : 1 << USB_CFG_DMINUS_BIT; }

// The packet's own CRC field: every packet arrives intact.
extern "C" unsigned sim_crc(unsigned, uchar len) __asm__("usbCrc16");
unsigned sim_crc(unsigned, uchar len)
{
    uchar *d = usbRxBuf + 1;
    return d[len] | (unsigned)d[len + 1] << 8;
}

static void collect(void)
{
    if (usbTxLen1 & 0x10)
        return;                      // NAK
    usbTxLen1 = USBPID_NAK;
    if (usbTxBuf1[0] != expect) {
        toggle_errors++;             // taken for a repeat, and dropped
        return;
    }
    expect ^= USBPID_DATA0 ^ USBPID_DATA1;
    uint8_t mod = usbTxBuf1[1], key = usbTxBuf1[3];
    if (key && key != key_down)
        for (int c = '\n'; c < 0x7f; c++)
            if (proto_key(c) == (key | (mod ? PROTO_KEY_SHIFT : 0)))
                typed += (char)c;
    key_down = key;
}

static void packet(uint8_t token, const void *data, uint8_t len, size_t size)
{
    usbInputBufOffset = USB_BUFSIZE; // so usbPoll() reads from usbRxBuf + 1
    memcpy(usbRxBuf + 1, data, size);
    usbRxToken = token;
    usbRxLen = len + 3;
}

// usbRequest_t is wider here than the 8 bytes on the wire: "unsigned" is 32 bits.
static void setup_packet(uint8_t type, uint8_t request, uint8_t value, uint8_t length)
{
    usbRequest_t rq;
    memset(&rq, 0, sizeof(rq));
    rq.bmRequestType = type;
    rq.bRequest = request;
    rq.wValue.bytes[0] = value;
    rq.wLength.bytes[0] = length;
    packet(USBPID_SETUP, &rq, 8, sizeof(rq));
}

static void configured(void)
{
    expect = USBPID_DATA0;
    key_down = 0;
    polling = true;
}

void sim_ms(void)
{
    sim_now++;
    usbTxLen = USBPID_NAK;           // the host reads any control reply
    if (polling && sim_now % 10 == 0) {
        uint8_t had = !(usbTxLen1 & 0x10);
        collect();
        if (had && stop_after && !--stop_after) {
            polling = false;
            stop_time = sim_now;
        }
    }
    if (polling || stop_after || !restart_in)
        return;
    uint32_t t = sim_now - stop_time - restart_in;
    if (restart_resets && t == 0)
        in_reset = true;
    if (t == 20)
        in_reset = false;
    if (t == 40) {
        usbDeviceAddr = 2 << 1;
        setup_packet(0, USBRQ_SET_CONFIGURATION, 1, 0);
    }
    if (t == 45) {
        typed.clear();
        restart_in = 0;
        configured();
    }
}

static void run(int ms)
{
    while (ms-- > 0) {
        loop();
        if (stop_time && !done_time)
            done_time = sim_now;
        sim_ms();
    }
}

static void set_leds(uint8_t leds)
{
    setup_packet(0x21, USBRQ_HID_SET_REPORT, 0, 1);
    run(2);
    packet(USBPID_OUT, &leds, 1, 1);
    run(100);
}

static void ask(uint8_t cmd)
{
    set_leds(7);
    set_leds(0);
    set_leds(cmd);
    set_leds(0);
}

static void restart(void)
{
    polling = false;
    in_reset = true;
    run(20);
    in_reset = false;
    run(20);
    usbDeviceAddr = 2 << 1;          // SET_ADDRESS: the assembler stores it
    setup_packet(0, USBRQ_SET_CONFIGURATION, 1, 0);
    run(2);
    configured();
    run(50);
}

static void check(const char *what, int n, bool ok)
{
    checks++;
    if (!ok) {
        failures++;
        printf("FAIL %s (%d): typed \"%s\", %d toggle errors, key down %02x\n", what, n,
               typed.c_str(), toggle_errors, key_down);
    }
}

static const std::string v = "<V:digikbd 1>\n";
static const std::string a = "<A:The quick brown fox jumps over the lazy dog 0123456789>\n";

static void expect_v(const char *what, int n)
{
    typed.clear();
    ask(PROTO_CMD_V);
    run(1000);
    check(what, n, typed == v && !toggle_errors && !key_down);
}

int main(void)
{
    setup();
    restart();
    expect_v("first start", 0);

    // An odd and an even number of reports before the restart.
    for (int n = 0; n < 4; n++) {
        if (n & 1) {
            queue_report(0, 0);
            run(20);
        }
        restart();
        expect_v("restart", n);
    }
    // The same, but a report is still queued when the host goes.
    for (int n = 0; n < 4; n++) {
        polling = false;
        queue_report(0, n & 1 ? 4 : 0);
        restart();
        expect_v("restart, report queued", n);
    }
    // SET_INTERFACE, and SET_CONFIGURATION with no reset.
    for (int n = 0; n < 4; n++) {
        polling = false;
        queue_report(0, 0);
        setup_packet(n & 1, n & 1 ? USBRQ_SET_INTERFACE : USBRQ_SET_CONFIGURATION, !(n & 1), 0);
        run(2);
        configured();
        expect_v("reconfigured", n);
    }

    // The host stops in the middle of an answer, after a press or a release.
    for (int n = 0; n < 20; n++) {
        // It never comes back: the device gives up, with no key left down.
        typed.clear();
        stop_after = 1 + n;
        stop_time = done_time = 0;
        ask(PROTO_CMD_A);
        run(1500);
        check("gives up", n, stop_time && done_time && done_time - stop_time <= TYPE_TIMEOUT_MS + 20);
        polling = true;              // it polls again, with no reset
        run(200);
        check("only a release after giving up", n, typed.size() <= 10 && !key_down);
        expect_v("after giving up", n);

        // It restarts, with and without a bus reset.
        for (int reset = 0; reset < 2; reset++) {
            typed.clear();
            stop_after = 1 + n;
            restart_in = 50;
            restart_resets = reset;
            ask(PROTO_CMD_A);
            run(500);
            check("nothing typed at the new session", n, typed == "" && !key_down &&
                  polling && !toggle_errors);
            expect_v("after a restart in an answer", n);
        }
    }
    typed.clear();
    ask(PROTO_CMD_A);
    run(100);
    check("whole answer", 0, typed == a && !toggle_errors);

    printf("sketch: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
