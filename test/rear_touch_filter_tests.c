// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

// Native tests for the rear-touch misclick filter. Run natively:
//
//   cc -std=c99 -Wall -Wextra -I vita/include test/rear_touch_filter_tests.c \
//      vita/src/rear_touch_filter.c -o /tmp/rear_touch_filter_tests && /tmp/rear_touch_filter_tests

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "rear_touch_filter.h"

/* The rear panel's active area on a PCH-1000/2000 (sceTouchGetPanelInfo). */
#define MIN_X 0
#define MIN_Y 108
#define MAX_X 1919
#define MAX_Y 889
#define MS 1000ull

static bool step(RearTouchFilter *f, uint8_t id, int x, int y, uint64_t t, int *ox, int *oy) {
  rear_touch_filter_begin(f);
  bool r = rear_touch_filter_judge(f, id, x, y, t, ox, oy);
  rear_touch_filter_end(f);
  return r;
}

static void lift(RearTouchFilter *f) {
  rear_touch_filter_begin(f);
  rear_touch_filter_end(f);
}

static RearTouchFilter make(void) {
  RearTouchFilter f;
  RearTouchFilterConfig c = rear_touch_filter_default_config();
  rear_touch_filter_init(&f, &c, MIN_X, MIN_Y, MAX_X, MAX_Y);
  return f;
}

static void test_hold_then_press(void) {
  RearTouchFilter f = make();
  int x, y;
  assert(!step(&f, 1, 800, 500, 0, &x, &y));
  assert(!step(&f, 1, 802, 500, 40 * MS, &x, &y));
  assert(step(&f, 1, 805, 501, 60 * MS, &x, &y));
  assert(x == 800 && y == 500); /* acts on the start position */
  assert(f.stats.pressed == 1);
}

static void test_brush_never_presses(void) {
  RearTouchFilter f = make();
  int x, y;
  assert(!step(&f, 2, 1100, 500, 0, &x, &y));
  assert(!step(&f, 2, 1100, 500, 30 * MS, &x, &y));
  lift(&f);
  assert(f.stats.dropped_short == 1 && f.stats.pressed == 0);
}

static void test_edge_and_center(void) {
  RearTouchFilter f = make();
  int x, y;
  /* resting finger at the right edge, as in the 2026-12-03 trace (1842,259) */
  assert(!step(&f, 3, 1842, 259, 0, &x, &y));
  assert(!step(&f, 3, 1842, 259, 500 * MS, &x, &y));
  lift(&f);
  /* top edge */
  assert(!step(&f, 4, 900, 150, 0, &x, &y));
  assert(!step(&f, 4, 900, 150, 500 * MS, &x, &y));
  lift(&f);
  /* centre strip */
  assert(!step(&f, 5, 970, 500, 0, &x, &y));
  assert(!step(&f, 5, 970, 500, 500 * MS, &x, &y));
  lift(&f);
  assert(f.stats.dropped_edge == 2 && f.stats.dropped_center == 1 && f.stats.pressed == 0);
}

static void test_drift_keeps_start_zone(void) {
  RearTouchFilter f = make();
  int x, y;
  /* finger resting in column 4 slowly drifts left into column 3 (x < 1280) */
  assert(!step(&f, 6, 1500, 600, 0, &x, &y));
  assert(step(&f, 6, 1490, 600, 100 * MS, &x, &y));
  assert(x == 1500);
  for (int i = 0; i < 30; i++)
    assert(step(&f, 6, 1490 - i * 8, 600, (200 + i * 10) * MS, &x, &y) && x == 1500);
}

static void test_slide_on_cancels(void) {
  RearTouchFilter f = make();
  int x, y;
  assert(!step(&f, 7, 700, 400, 0, &x, &y));
  assert(!step(&f, 7, 900, 400, 20 * MS, &x, &y)); /* moved 200 px before the hold */
  assert(!step(&f, 7, 900, 400, 200 * MS, &x, &y));
  assert(f.stats.dropped_travel == 1);
}

static void test_off_passes_through(void) {
  RearTouchFilter f;
  RearTouchFilterConfig c = rear_touch_filter_default_config();
  const char *txt = "# comment\nfilter = off\n";
  assert(rear_touch_filter_parse(&c, txt, strlen(txt)) == 1);
  rear_touch_filter_init(&f, &c, MIN_X, MIN_Y, MAX_X, MAX_Y);
  int x, y;
  assert(step(&f, 8, 1842, 259, 0, &x, &y));
  assert(step(&f, 8, 1700, 300, 2 * MS, &x, &y) && x == 1700);
}

static void test_parse(void) {
  RearTouchFilterConfig c = rear_touch_filter_default_config();
  const char *txt = "hold_ms=80\r\nedge_px = 90\ncenter_px=0\ntravel_px=abc\nbogus=1\n"
                    "hold_ms=99999\n";
  assert(rear_touch_filter_parse(&c, txt, strlen(txt)) == 4);
  assert(c.hold_ms == 500 && c.edge_px == 90 && c.center_px == 0 && c.travel_px == 120);
  assert(c.enabled);
}

static void test_two_fingers(void) {
  RearTouchFilter f = make();
  int x, y;
  rear_touch_filter_begin(&f);
  assert(!rear_touch_filter_judge(&f, 1, 1842, 259, 0, &x, &y)); /* resting */
  assert(!rear_touch_filter_judge(&f, 2, 800, 500, 0, &x, &y));  /* press */
  rear_touch_filter_end(&f);
  rear_touch_filter_begin(&f);
  assert(!rear_touch_filter_judge(&f, 1, 1842, 259, 70 * MS, &x, &y));
  assert(rear_touch_filter_judge(&f, 2, 800, 500, 70 * MS, &x, &y));
  rear_touch_filter_end(&f);
}

int main(void) {
  test_hold_then_press();
  test_brush_never_presses();
  test_edge_and_center();
  test_drift_keeps_start_zone();
  test_slide_on_cancels();
  test_off_passes_through();
  test_parse();
  test_two_fingers();
  printf("rear_touch_filter_tests: all passed\n");
  return 0;
}
