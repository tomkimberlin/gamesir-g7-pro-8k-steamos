// Enhanced report (0x12) byte 60 carries Capture and M.
// Feed Steam's existing Guide chords from the same pad without a second device.
enum command { CMD_NONE, CMD_SCREENSHOT, CMD_QUICK_ACCESS };
enum phase { IDLE, GUIDE_DOWN, CHORD_DOWN, CHORD_RELEASED, ALL_RELEASED };
enum { CAPTURE_BIT = 0x02, M_BIT = 0x20 };

struct shortcuts {
    int initialized, m_held, capture_held, m_blocked;
    int64_t m_at, capture_due, quick_due, deadline;
    enum command action;
    enum phase phase;
};

static int other_modifiers(const byte *e) {
    unsigned hat = e[5] & 15;
    return (e[5] & 0xf0) || (hat != 15 && hat != 8) || e[6] ||
           (e[60] & 0x1b) || (e[63] & 3) || e[8] > 30 || e[9] > 30;
}

// Called for each enhanced report. A tap is decided on release. Holding M,
// using a button combination or quickly double tapping cancels the shortcut.
static void shortcut_sample(struct shortcuts *s, const byte *e, int64_t t) {
    int m = !!(e[60] & M_BIT), c = !!(e[60] & CAPTURE_BIT);
    if (!s->initialized) {
        s->initialized = 1;
        s->m_blocked = 1;
    } else {
        if (m && !s->m_held) {
            s->m_at = t;
            s->m_blocked = !!s->quick_due || !!s->capture_due || s->phase != IDLE;
            s->quick_due = 0;
        }
        if ((m || s->m_held) && other_modifiers(e))
            s->m_blocked = 1;
        if (!m && s->m_held && !s->m_blocked && t - s->m_at <= 650 * MS)
            s->quick_due = t + 235 * MS;
        if (c && !s->capture_held && !m && !s->m_held && s->phase == IDLE) {
            s->quick_due = 0;
            s->capture_due = t + 32 * MS;
        }
        if (m || (e[60] & 1)) {
            s->capture_due = 0;
            s->quick_due = 0;
        }
    }
    s->m_held = m;
    s->capture_held = c;
}

// Move only one phase at a time. A scheduler stall must not skip the Guide lead
// or release the Guide key before A/RT. Never sleep inside the USB loop.
static int shortcut_tick(struct shortcuts *s, int64_t t) {
    if (s->phase == IDLE) {
        if (s->capture_due && t >= s->capture_due)
            s->action = CMD_SCREENSHOT;
        else if (s->quick_due && t >= s->quick_due)
            s->action = CMD_QUICK_ACCESS;
        else
            return 0;
        s->capture_due = s->quick_due = 0;
        s->phase = GUIDE_DOWN;
        s->deadline = t + 50 * MS;
    } else if (t >= s->deadline) {
        switch (s->phase) {
        case GUIDE_DOWN:
            s->phase = CHORD_DOWN;
            s->deadline = t + 70 * MS;
            break;
        case CHORD_DOWN:
            s->phase = CHORD_RELEASED;
            s->deadline = t + 48 * MS;
            break;
        case CHORD_RELEASED:
            s->phase = ALL_RELEASED;
            s->deadline = t + 12 * MS;
            break;
        default:
            s->action = CMD_NONE;
            s->phase = IDLE;
            break;
        }
    } else {
        return 0;
    }
    return 1;
}

static void shortcut_apply(const struct shortcuts *s, byte *p) {
    if (!s)
        return; // Default install. Keep the native Share bit and all other controls.
    p[4] &= ~0x80u; // Consume the original Capture binding to avoid two actions.
    if (s->phase == IDLE)
        return;
    // Suppress other Guide combinations during this short, bounded sequence.
    // Keep live IMU data intact. Resume the real pad state after release.
    memset(p + 3, 0, 14);
    if (s->phase == ALL_RELEASED)
        return;
    p[4] = 0x10;
    if (s->phase == CHORD_DOWN) {
        if (s->action == CMD_QUICK_ACCESS)
            p[3] = 1;
        else {
            p[4] |= 2;
            p[16] = 255;
        }
    }
}

static void test_shortcuts(void) {
    struct shortcuts s = {0};
    byte e[64] = {[5] = 15}, p[LEN] = {[3] = 2, [4] = 128, [7] = 42, [17] = 9};

    // Without the option, Share and the game controls pass through unchanged.
    shortcut_apply(NULL, p);
    assert(p[4] == 128 && p[3] == 2 && p[7] == 42);
    shortcut_apply(&s, p);
    assert(!p[4] && p[3] == 2 && p[7] == 42);

    shortcut_sample(&s, e, 0);
    e[60] = CAPTURE_BIT;
    shortcut_sample(&s, e, 10 * MS);
    assert(!shortcut_tick(&s, 25 * MS));
    assert(shortcut_tick(&s, 42 * MS));
    shortcut_apply(&s, p);
    assert(p[4] == 16 && !p[16] && !p[3] && !p[7] && p[17] == 9);
    assert(shortcut_tick(&s, 93 * MS));
    shortcut_apply(&s, p);
    assert(p[4] == 18 && p[16] == 255 && !p[3]);
    assert(shortcut_tick(&s, 164 * MS));
    shortcut_apply(&s, p);
    assert(p[4] == 16 && !p[16]);
    assert(shortcut_tick(&s, 213 * MS));
    shortcut_apply(&s, p);
    assert(!p[4] && !p[16]);
    assert(shortcut_tick(&s, 230 * MS));
    shortcut_sample(&s, e, 500 * MS);
    assert(!shortcut_tick(&s, 600 * MS)); // Still holding Capture.

    e[60] = 0;
    shortcut_sample(&s, e, 700 * MS);
    e[60] = M_BIT;
    shortcut_sample(&s, e, 800 * MS);
    e[60] = 0;
    shortcut_sample(&s, e, 975 * MS);
    assert(!shortcut_tick(&s, 1100 * MS));
    assert(shortcut_tick(&s, 1210 * MS));
    assert(shortcut_tick(&s, 1261 * MS));
    shortcut_apply(&s, p);
    assert(p[4] == 16 && p[3] == 1 && !p[16]);
    assert(shortcut_tick(&s, 1500 * MS)); // Late wakeup still releases A first.
    shortcut_apply(&s, p);
    assert(p[4] == 16 && !p[3]);

    // Holds, double taps, modifiers and buttons already down on reconnect.
    const byte modifiers[][2] = {{60, CAPTURE_BIT}, {60, 8}, {63, 1}, {6, 16},
                                 {6, 1}, {5, 1}, {8, 255}, {9, 255}};
    for (size_t i = 0; i < sizeof modifiers / sizeof modifiers[0]; i++) {
        s = (struct shortcuts){0};
        byte chord[64] = {[5] = 15};
        shortcut_sample(&s, chord, 0);
        chord[60] = M_BIT;
        shortcut_sample(&s, chord, 50 * MS);
        chord[modifiers[i][0]] = modifiers[i][1];
        chord[60] |= M_BIT;
        shortcut_sample(&s, chord, 95 * MS);
        shortcut_sample(&s, e, 150 * MS);
        assert(!shortcut_tick(&s, 1100 * MS));
    }
    s = (struct shortcuts){0};
    byte held[64] = {[5] = 15, [60] = M_BIT};
    shortcut_sample(&s, held, 0);
    shortcut_sample(&s, e, 30 * MS);
    assert(!shortcut_tick(&s, 300 * MS));
    shortcut_sample(&s, held, 350 * MS);
    shortcut_sample(&s, e, 1200 * MS);
    assert(!shortcut_tick(&s, 1500 * MS));
    shortcut_sample(&s, held, 1550 * MS);
    shortcut_sample(&s, e, 1620 * MS);
    shortcut_sample(&s, held, 1700 * MS);
    shortcut_sample(&s, e, 1780 * MS);
    assert(!shortcut_tick(&s, 2200 * MS));
    puts("PASS: default Share, Steam shortcuts, release order, holds, double M and modifiers");
}
