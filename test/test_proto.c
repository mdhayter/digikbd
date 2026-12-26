// Copyright Mark Hayter.
// SPDX-License-Identifier: GPL-2.0-only
//
// Host test of digikbd's protocol logic (digikbd/proto.c): feeds timestamped LED
// states to proto_step() and checks what it would type.
//
//   test_proto           run the tests
//   test_proto --dump    print each response's keyboard reports as JSON, for the
//                        check.py tests (test/test_check.py)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../digikbd/proto.h"

static int failures;
static int checks;

#define CHECK(cond, ...)                                              \
    do {                                                              \
        checks++;                                                     \
        if (!(cond)) {                                                \
            failures++;                                               \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);               \
            printf(__VA_ARGS__);                                      \
            printf("\n");                                             \
        }                                                             \
    } while (0)

// ---- the response text ---------------------------------------------------

static void response(uint8_t cmd, const struct proto_r *r, char *out, size_t size)
{
    size_t n = 0;
    int16_t c;
    for (uint8_t i = 0; (c = proto_char(cmd, r, i)) >= 0 && n + 1 < size; i++)
        out[n++] = (char)c;
    out[n] = 0;
}

static void test_text(void)
{
    char buf[256];

    response(PROTO_CMD_A, NULL, buf, sizeof(buf));
    CHECK(!strcmp(buf, "<A:The quick brown fox jumps over the lazy dog 0123456789>\n"), "A: %s", buf);

    char want[256] = "<B:";
    size_t n = strlen(want);
    for (int c = 0x21; c <= 0x7e; c++)
        want[n++] = (char)c;
    strcpy(want + n, ">\n");
    response(PROTO_CMD_B, NULL, buf, sizeof(buf));
    CHECK(!strcmp(buf, want), "B: %s", buf);
    CHECK(strlen(buf) == 3 + 94 + 2, "B length %zu", strlen(buf));

    response(PROTO_CMD_V, NULL, buf, sizeof(buf));
    CHECK(!strcmp(buf, "<V:digikbd 1>\n"), "V: %s", buf);

    // R: CRC values from an independent implementation (CRC-8/SMBUS).
    static const struct { struct proto_r r; const char *text; } r[] = {
        {{0x12345678u, 0x0132, 0x03, 0x02, 0x90}, "<R:12345678:0132:03:02:90:0a>\n"},
        {{0x00000000u, 0x0000, 0x00, 0x00, 0x00}, "<R:00000000:0000:00:00:00:b2>\n"},
        {{0xdeadbeefu, 0xffff, 0xff, 0xff, 0x84}, "<R:deadbeef:ffff:ff:ff:84:65>\n"},
        {{0x0000000fu, 0x0abc, 0x1d, 0x00, 0x0f}, "<R:0000000f:0abc:1d:00:0f:71>\n"},
    };
    for (size_t k = 0; k < sizeof(r) / sizeof(r[0]); k++) {
        response(PROTO_CMD_R, &r[k].r, buf, sizeof(buf));
        CHECK(!strcmp(buf, r[k].text), "R %08x: %s", r[k].r.value, buf);
    }

    for (uint8_t cmd = 0; cmd < 8; cmd++) {
        if (cmd == PROTO_CMD_A || cmd == PROTO_CMD_B || cmd == PROTO_CMD_R || cmd == PROTO_CMD_V)
            continue;
        CHECK(proto_char(cmd, NULL, 0) == -1, "no response for %u", cmd);
    }
}

static void test_crc(void)
{
    CHECK(proto_crc8((const uint8_t *)"123456789", 9) == 0xf4, "CRC-8/SMBUS check value");
    CHECK(proto_crc8((const uint8_t *)"12345678", 8) == 0xc7, "CRC of 12345678");
    CHECK(proto_crc8((const uint8_t *)"", 0) == 0x00, "CRC of nothing");
}

// ---- the key map ---------------------------------------------------------

static void test_keys(void)
{
    uint8_t seen[256] = {0};
    for (int c = 0x20; c <= 0x7e; c++) {
        uint8_t k = proto_key((char)c);
        CHECK(k != 0, "no key for %c", c);
        CHECK(!seen[k], "key 0x%02x for %c is also used for %c", k, c, seen[k]);
        seen[k] = (uint8_t)c;
        uint8_t usage = k & ~PROTO_KEY_SHIFT;
        CHECK(usage >= 0x04 && usage <= 0x38 && usage != 0x28 && usage != 0x29 &&
              usage != 0x2a && usage != 0x2b && usage != 0x32,
              "usage 0x%02x for %c", usage, c);
    }
    CHECK(proto_key('\n') == 0x28, "Enter");
    CHECK(proto_key('\t') == 0, "no tab");
    CHECK(proto_key(0x7f) == 0, "no DEL");

    static const struct { char c; uint8_t key; } spot[] = {
        {'a', 0x04}, {'z', 0x1d}, {'A', 0x84}, {'Z', 0x9d}, {'1', 0x1e}, {'9', 0x26},
        {'0', 0x27}, {' ', 0x2c}, {'!', 0x9e}, {'@', 0x9f}, {')', 0xa7}, {'-', 0x2d},
        {'_', 0xad}, {'\\', 0x31}, {'|', 0xb1}, {';', 0x33}, {':', 0xb3}, {'\'', 0x34},
        {'"', 0xb4}, {'`', 0x35}, {'~', 0xb5}, {'/', 0x38}, {'?', 0xb8},
    };
    for (size_t k = 0; k < sizeof(spot) / sizeof(spot[0]); k++)
        CHECK(proto_key(spot[k].c) == spot[k].key, "key for %c: 0x%02x, want 0x%02x",
              spot[k].c, proto_key(spot[k].c), spot[k].key);
}

// ---- the state machine ---------------------------------------------------

struct sim {
    struct proto p;
    uint32_t now;
    uint8_t cmds[16];                // commands returned, in order
    uint32_t when[16];               // and when
    int n;
};

static void sim_init(struct sim *s, uint32_t start)
{
    memset(s, 0, sizeof(*s));
    proto_init(&s->p);
    s->now = start;
}

// Hold the LED byte for ms, stepping every millisecond as the firmware's loop
// does (it steps faster than that).
static void hold(struct sim *s, uint8_t leds, uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t++, s->now++) {
        uint8_t cmd = proto_step(&s->p, s->now, leds);
        if (cmd != PROTO_CMD_NONE && s->n < 16) {
            s->cmds[s->n] = cmd;
            s->when[s->n] = s->now;
            s->n++;
            proto_resync(&s->p, s->now, leds);
        }
    }
}

static void arm(struct sim *s)
{
    hold(s, 7, 100);
    hold(s, 0, 100);
}

static void command(struct sim *s, uint8_t state)
{
    hold(s, state, 100);
    hold(s, 0, 100);
}

#define EXPECT(s, ...)                                                        \
    do {                                                                      \
        const uint8_t want_[] = {__VA_ARGS__};                                \
        int nw_ = (int)sizeof(want_);                                         \
        int same_ = (s)->n == nw_ && !memcmp((s)->cmds, want_, (size_t)nw_);  \
        CHECK(same_, "%s: got %d commands (first %u), want %d (first %u)",    \
              name, (s)->n, (s)->n ? (s)->cmds[0] : 0, nw_, nw_ ? want_[0] : 0); \
    } while (0)

#define NOTHING(s) CHECK((s)->n == 0, "%s: typed %d responses (first %u)", name, (s)->n, (s)->cmds[0])

static void test_states(uint32_t start)
{
    struct sim s;
    const char *name;

    name = "each command";
    static const uint8_t cmds[] = {PROTO_CMD_A, PROTO_CMD_B, PROTO_CMD_R, PROTO_CMD_V};
    for (size_t k = 0; k < sizeof(cmds); k++) {
        sim_init(&s, start);
        hold(&s, 0, 500);
        arm(&s);
        command(&s, cmds[k]);
        hold(&s, 0, 500);
        EXPECT(&s, cmds[k]);
    }

    name = "types once 0 settles: 50 ms after the change";
    sim_init(&s, start);
    hold(&s, 0, 200);
    arm(&s);
    hold(&s, PROTO_CMD_A, 100);
    uint32_t zero_at = s.now;
    hold(&s, 0, 200);
    EXPECT(&s, PROTO_CMD_A);
    CHECK(s.n == 1 && s.when[0] - zero_at == PROTO_SETTLE_MS, "%s: after %u ms", name,
          s.n ? s.when[0] - zero_at : 0);

    name = "unarmed command";
    sim_init(&s, start);
    hold(&s, 0, 200);
    command(&s, PROTO_CMD_A);
    command(&s, PROTO_CMD_R);
    NOTHING(&s);

    name = "first report is already 7, then 0: arms";
    sim_init(&s, start);
    hold(&s, 7, 200);
    hold(&s, 0, 200);
    command(&s, PROTO_CMD_A);
    EXPECT(&s, PROTO_CMD_A);

    name = "no report yet (0xff) is not 7";
    sim_init(&s, start);
    hold(&s, PROTO_LED_NONE, 200);
    hold(&s, 0, 200);
    command(&s, PROTO_CMD_A);
    NOTHING(&s);

    name = "Caps with others disarms";
    static const uint8_t caps[] = {2, 3, 6};
    for (size_t k = 0; k < sizeof(caps); k++) {
        sim_init(&s, start);
        hold(&s, 0, 200);
        arm(&s);
        command(&s, caps[k]);
        command(&s, PROTO_CMD_A);   // the arm is gone
        NOTHING(&s);
    }

    name = "Compose and Kana are ignored";
    sim_init(&s, start);
    hold(&s, 0x18, 200);
    hold(&s, 0x1f, 100);
    hold(&s, 0x08, 100);
    hold(&s, 0x11, 100);
    hold(&s, 0x10, 200);
    EXPECT(&s, PROTO_CMD_A);

    name = "one command per arm";
    sim_init(&s, start);
    hold(&s, 0, 200);
    arm(&s);
    command(&s, PROTO_CMD_A);
    command(&s, PROTO_CMD_B);
    EXPECT(&s, PROTO_CMD_A);

    name = "arm again for the next command";
    sim_init(&s, start);
    hold(&s, 0, 200);
    arm(&s);
    command(&s, PROTO_CMD_A);
    arm(&s);
    command(&s, PROTO_CMD_R);
    arm(&s);
    command(&s, PROTO_CMD_R);
    EXPECT(&s, PROTO_CMD_A, PROTO_CMD_R, PROTO_CMD_R);

    name = "arm times out after 2 s";
    sim_init(&s, start);
    hold(&s, 0, 200);
    arm(&s);
    hold(&s, 0, PROTO_ARM_TIMEOUT_MS);
    command(&s, PROTO_CMD_A);
    NOTHING(&s);

    name = "command just inside 2 s";
    sim_init(&s, start);
    hold(&s, 0, 200);
    hold(&s, 7, 100);
    hold(&s, 0, 100);
    hold(&s, 0, PROTO_ARM_TIMEOUT_MS - 100 - PROTO_SETTLE_MS - 10);
    command(&s, PROTO_CMD_A);
    EXPECT(&s, PROTO_CMD_A);

    name = "command state held past 2 s";
    sim_init(&s, start);
    hold(&s, 0, 200);
    arm(&s);
    hold(&s, PROTO_CMD_A, PROTO_ARM_TIMEOUT_MS + 100);
    hold(&s, 0, 200);
    NOTHING(&s);

    name = "states shorter than 50 ms do not count";
    sim_init(&s, start);
    hold(&s, 0, 200);
    hold(&s, 7, PROTO_SETTLE_MS - 1);
    hold(&s, 0, 200);
    command(&s, PROTO_CMD_A);
    arm(&s);
    hold(&s, PROTO_CMD_B, PROTO_SETTLE_MS - 1);
    hold(&s, 0, 200);
    command(&s, PROTO_CMD_A);
    EXPECT(&s, PROTO_CMD_A);

    name = "several reports in a row settle once";
    sim_init(&s, start);
    hold(&s, 0, 200);
    hold(&s, 1, 10);
    hold(&s, 3, 10);
    hold(&s, 7, 100);
    hold(&s, 4, 10);
    hold(&s, 0, 100);
    command(&s, PROTO_CMD_V);
    EXPECT(&s, PROTO_CMD_V);

    name = "7 during a command starts a new arm";
    sim_init(&s, start);
    hold(&s, 0, 200);
    arm(&s);
    hold(&s, PROTO_CMD_A, 100);
    hold(&s, 7, 100);
    hold(&s, 0, 100);
    command(&s, PROTO_CMD_B);
    EXPECT(&s, PROTO_CMD_B);

    name = "7 then something else does not arm";
    sim_init(&s, start);
    hold(&s, 0, 200);
    hold(&s, 7, 100);
    hold(&s, 5, 100);
    hold(&s, 0, 100);
    command(&s, PROTO_CMD_A);
    NOTHING(&s);

    name = "LED state when typing ends counts as settled";
    sim_init(&s, start);
    hold(&s, 0, 200);
    arm(&s);
    hold(&s, PROTO_CMD_A, 100);
    hold(&s, 0, PROTO_SETTLE_MS + 1);   // types on the last step
    proto_resync(&s.p, s.now, 7);   // the host set 7 while it typed
    hold(&s, 7, 200);
    hold(&s, 0, 200);
    command(&s, PROTO_CMD_B);
    EXPECT(&s, PROTO_CMD_A);

    name = "busy while armed";
    sim_init(&s, start);
    hold(&s, 0, 200);
    CHECK(!proto_busy(&s.p), "%s: idle", name);
    arm(&s);
    CHECK(proto_busy(&s.p), "%s: armed", name);
    hold(&s, 0, PROTO_ARM_TIMEOUT_MS);
    hold(&s, 0, 1);
    CHECK(!proto_busy(&s.p), "%s: timed out", name);
}

static void test_mix(void)
{
    // Consecutive inputs give unrelated outputs.
    uint32_t a = proto_mix(1), b = proto_mix(2);
    CHECK(a != b && a != 1 && b != 2, "mix");
    int bits = __builtin_popcount(a ^ b);
    CHECK(bits > 8 && bits < 24, "mix avalanche: %d bits differ", bits);
    CHECK(proto_mix(0) == 0, "fmix32(0) is 0");
}

// ---- --dump ----------------------------------------------------------------

// Each response as the boot keyboard reports the firmware sends: a press
// [modifier, usage] then a release [0, 0] for every character.
static void dump(void)
{
    static const struct { const char *name; uint8_t cmd; struct proto_r r; } r[] = {
        {"A", PROTO_CMD_A, {0}},
        {"B", PROTO_CMD_B, {0}},
        {"V", PROTO_CMD_V, {0}},
        {"R_12345678", PROTO_CMD_R, {0x12345678u, 0x0132, 0x03, 0x02, 0x90}},
        {"R_deadbeef", PROTO_CMD_R, {0xdeadbeefu, 0xffff, 0xff, 0xff, 0x84}},
    };
    printf("{\n");
    for (size_t k = 0; k < sizeof(r) / sizeof(r[0]); k++) {
        printf("  \"%s\": [", r[k].name);
        int16_t c;
        for (uint8_t i = 0; (c = proto_char(r[k].cmd, &r[k].r, i)) >= 0; i++) {
            uint8_t key = proto_key((char)c);
            printf("%s[%d, %d], [0, 0]", i ? ", " : "", (key & PROTO_KEY_SHIFT) ? 2 : 0,
                   key & ~PROTO_KEY_SHIFT);
        }
        printf("]%s\n", k + 1 < sizeof(r) / sizeof(r[0]) ? "," : "");
    }
    printf("}\n");
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--dump")) {
        dump();
        return 0;
    }
    test_text();
    test_crc();
    test_keys();
    test_states(0);
    test_states(0xffffff00u);        // millis() wraps during the run
    test_mix();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
