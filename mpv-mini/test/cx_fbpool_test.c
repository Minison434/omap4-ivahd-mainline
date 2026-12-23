/* SPDX-License-Identifier: Apache-2.0 */
/* Copyright 2026 Minison434. Made with Claude, an AI model by Anthropic. */
/*
 * Test of the OMAP frame buffer accounting.
 *
 * Simulation: a decoder (main thread) hands out frames from a pool of 48
 * buffers, the VO runs in its own pthread. Inside the decoder the player
 * destroys 10% of the pictures before display, the rest go to a VO queue of 3.
 *
 * Build and run (from the src directory of mpv-mini with the patches applied,
 * copy this file to src/test/ first):
 *   gcc -std=c11 -Wall -O1 -g -fsanitize=thread -pthread -Ivideo/out \
 *       test/cx_fbpool_test.c -o /tmp/cx_fbpool_test
 *   /tmp/cx_fbpool_test
 * If ThreadSanitizer stops with "unexpected memory mapping", run it as
 *   setarch -R /tmp/cx_fbpool_test
 *
 * The test uses video/out/cx_fbpool.h only.
 */

#include <pthread.h>
#include <sched.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cx_fbpool.h"

#define POOL 48
#define CODEC_REFS 5
#define VO_DEPTH 3
#define HELD_LIMIT 20
#define HELD_MAX 32
#define FRAMES 10000
#define RESET_AT 2000
#define GATE_FRAMES 200

#define REQUIRE(cond, ...) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); \
        fprintf(stderr, __VA_ARGS__); \
        fputc('\n', stderr); \
        exit(1); \
    } \
} while (0)

struct buf {
    bool free;      // the codec does not hold the buffer
    bool locked;    // old logic only: cleared on VO dequeue
    atomic_int img_refs;
    atomic_int vo_refs;
};

struct sim {
    struct buf bufs[POOL];
    bool old_logic;
    pthread_mutex_t m;
    struct buf *vo_q[VO_DEPTH];
    int vo_n;
    struct buf *held[HELD_MAX];   // pictures the player still holds after the VO
    int held_n;
    bool done;
    bool gate;                    // do not release held after a reset
    unsigned vo_seed;
};

struct stats {
    int out;
    int destroyed;
    int queued;
    int live_skips;               // free for the codec, but the picture is alive
    int live_skips_after_reset;
    int held_at_reset;
    int exhausted_at;             // old logic only
};

static unsigned xr(unsigned *s)
{
    unsigned x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}

static bool buf_ok(struct sim *s, struct buf *b)
{
    if (s->old_logic)
        return b->free && !b->locked;
    return cx_fb_reusable(b->free, &b->img_refs, &b->vo_refs);
}

// Called with s->m held.
static struct buf *pick(struct sim *s, unsigned *seed, struct stats *st, bool after_reset)
{
    int start = (int)(xr(seed) % POOL);
    struct buf *found = NULL;
    for (int k = 0; k < POOL; k++) {
        struct buf *b = &s->bufs[(start + k) % POOL];
        if (!found && buf_ok(s, b))
            found = b;
        if (b->free && atomic_load(&b->img_refs) > 0) {
            st->live_skips++;
            if (after_reset)
                st->live_skips_after_reset++;
        }
    }
    return found;
}

// VO: takes the head of the queue (vo_unref), releases the picture now or later.
static void *vo_thread(void *arg)
{
    struct sim *s = arg;
    unsigned seed = s->vo_seed;

    for (;;) {
        pthread_mutex_lock(&s->m);
        if (s->done && s->vo_n == 0 && s->held_n == 0) {
            pthread_mutex_unlock(&s->m);
            break;
        }
        if (s->vo_n > 0 && (s->done || xr(&seed) % 3 != 0)) {
            struct buf *b = s->vo_q[0];
            memmove(&s->vo_q[0], &s->vo_q[1], (s->vo_n - 1) * sizeof(s->vo_q[0]));
            s->vo_n--;
            cx_fb_vo_unref(&b->vo_refs);
            if (atomic_load(&b->vo_refs) == 0)
                b->locked = false;
            if (xr(&seed) & 1) {
                cx_fb_img_unref(&b->img_refs);
            } else {
                s->held[s->held_n++] = b;
            }
        }
        if (s->held_n > 0 && (s->done || (!s->gate && (xr(&seed) & 1)))) {
            int i = (int)(xr(&seed) % s->held_n);
            struct buf *b = s->held[i];
            s->held[i] = s->held[--s->held_n];
            cx_fb_img_unref(&b->img_refs);
        }
        pthread_mutex_unlock(&s->m);
        sched_yield();
    }
    return NULL;
}

static void run_sim(const char *name, bool old_logic, int reset_at, struct stats *st)
{
    struct sim s;
    memset(&s, 0, sizeof(s));
    s.old_logic = old_logic;
    s.vo_seed = 777;
    pthread_mutex_init(&s.m, NULL);
    for (int i = 0; i < POOL; i++) {
        s.bufs[i].free = true;
        atomic_init(&s.bufs[i].img_refs, 0);
        atomic_init(&s.bufs[i].vo_refs, 0);
    }

    memset(st, 0, sizeof(*st));
    st->exhausted_at = -1;

    struct buf *ring[CODEC_REFS];   // codec reference frames
    int ring_n = 0;
    bool did_reset = false;
    bool after_reset = false;
    int gate_left = 0;
    unsigned seed = 12345;

    pthread_t th;
    pthread_create(&th, NULL, vo_thread, &s);

    for (int f = 0; f < FRAMES; f++) {
        pthread_mutex_lock(&s.m);

        if (!did_reset && f >= reset_at && reset_at >= 0 && s.vo_n > 0) {
            // reset: the codec returns all buffers, the VO queue drains,
            // pictures stay with the player and die AFTER the reset
            for (int i = 0; i < POOL; i++)
                s.bufs[i].free = true;
            ring_n = 0;
            while (s.vo_n > 0) {
                struct buf *b = s.vo_q[0];
                memmove(&s.vo_q[0], &s.vo_q[1], (s.vo_n - 1) * sizeof(s.vo_q[0]));
                s.vo_n--;
                cx_fb_vo_unref(&b->vo_refs);
                s.held[s.held_n++] = b;
            }
            st->held_at_reset = s.held_n;
            s.gate = true;
            gate_left = GATE_FRAMES;
            did_reset = true;
            after_reset = true;
        }

        if (s.gate && (--gate_left <= 0 || s.held_n >= HELD_LIMIT))
            s.gate = false;

        // backpressure: as with a real VO, the decoder waits for queue and held
        while (s.vo_n >= VO_DEPTH || s.held_n >= HELD_LIMIT) {
            if (s.gate && s.held_n >= HELD_LIMIT)
                s.gate = false;
            pthread_mutex_unlock(&s.m);
            sched_yield();
            pthread_mutex_lock(&s.m);
        }

        struct buf *b = pick(&s, &seed, st, after_reset);
        if (!b) {
            if (old_logic) {
                st->exhausted_at = f;
                pthread_mutex_unlock(&s.m);
                break;
            }
            fprintf(stderr, "FAIL %s: no free buffer at frame %d\n", name, f);
            exit(1);
        }
        // the old logic does not count pictures: check the new one only
        REQUIRE(old_logic || (atomic_load(&b->img_refs) == 0 && atomic_load(&b->vo_refs) == 0),
                "%s: buffer handed to codec while referenced (frame %d)", name, f);

        b->free = false;
        b->locked = true;
        if (ring_n == CODEC_REFS) {
            ring[0]->free = true;
            memmove(&ring[0], &ring[1], (ring_n - 1) * sizeof(ring[0]));
            ring_n--;
        }
        ring[ring_n++] = b;

        cx_fb_img_ref(&b->img_refs);    // the player got the picture
        st->out++;
        if (xr(&seed) % 10 == 0) {
            cx_fb_img_unref(&b->img_refs);  // destroyed before display
            st->destroyed++;
        } else {
            cx_fb_vo_ref(&b->vo_refs);
            s.vo_q[s.vo_n++] = b;
            st->queued++;
        }
        pthread_mutex_unlock(&s.m);
    }

    pthread_mutex_lock(&s.m);
    s.done = true;
    pthread_mutex_unlock(&s.m);
    pthread_join(th, NULL);

    // end: the codec returned everything, all pictures and the queue are drained
    for (int i = 0; i < POOL; i++)
        s.bufs[i].free = true;

    if (!old_logic) {
        REQUIRE(st->exhausted_at == -1, "%s: pool exhausted", name);
        for (int i = 0; i < POOL; i++) {
            REQUIRE(buf_ok(&s, &s.bufs[i]), "%s: buffer %d not free at the end", name, i);
        }
    }

    printf("%s: frames %d, out %d, destroyed %d, queued %d, live_skips %d (after reset %d), "
           "held_at_reset %d, exhausted_at %d\n",
           name, FRAMES, st->out, st->destroyed, st->queued, st->live_skips,
           st->live_skips_after_reset, st->held_at_reset, st->exhausted_at);

    pthread_mutex_destroy(&s.m);
}

static void test_stall(void)
{
    struct cx_stall s;
    memset(&s, 0, sizeof(s));

    // retries every 5 ms: true exactly from 2 s on
    for (int64_t t = 0; t < 2000000; t += 5000)
        REQUIRE(!cx_stall_expired(&s, t), "stall expired too early at %lld us", (long long)t);
    REQUIRE(cx_stall_expired(&s, 2000000), "stall not expired at 2 s");
    REQUIRE(cx_stall_expired(&s, 2005000), "stall lost after 2 s");

    // a gap over 500 ms restarts the series
    REQUIRE(!cx_stall_expired(&s, 2005000 + 600000), "pause did not reset stall");
    REQUIRE(!cx_stall_expired(&s, 2610000), "new series expired at once");

    // explicit reset
    cx_stall_reset(&s);
    REQUIRE(!cx_stall_expired(&s, 3000000), "reset did not clear stall");
    // retries every 5 ms: the series expires after exactly 2 s again
    for (int64_t t = 3005000; t < 5000000; t += 5000)
        REQUIRE(!cx_stall_expired(&s, t), "stall expired too early after reset at %lld us", (long long)t);
    REQUIRE(cx_stall_expired(&s, 5000000), "stall not expired 2 s after reset");

    printf("stall: OK\n");
}

int main(void)
{
    struct stats st;

    run_sim("normal", false, -1, &st);
    REQUIRE(st.out == FRAMES, "normal: out %d != %d", st.out, FRAMES);

    run_sim("reset", false, RESET_AT, &st);
    REQUIRE(st.out == FRAMES, "reset: out %d != %d", st.out, FRAMES);
    REQUIRE(st.held_at_reset > 0, "reset: no live images at reset, scenario not exercised");
    REQUIRE(st.live_skips_after_reset > 0, "reset: live image buffer was never skipped");

    // control: the old logic (buffer released via VO only) must drain the pool
    run_sim("control (old logic)", true, -1, &st);
    REQUIRE(st.exhausted_at >= 0 && st.exhausted_at < FRAMES,
            "control: old logic did not exhaust the pool");

    test_stall();

    printf("cx_fbpool_test: OK\n");
    return 0;
}
