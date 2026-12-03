// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
/**
 * @file rear_touch_filter.h
 * @brief Misclick filter for the rear touch panel (PS Remote Play fork)
 *
 * Hands rest on the rear panel while playing. A trace of one session (2026-12-03) showed two to
 * four fingers resting at once, near the outer edges and corners, drifting a few pixels, and
 * brushing new spots for a frame or two. Without a filter every one of those is a press.
 *
 * Each rear touch is judged on its own:
 *  - It counts for the place it started, until it lifts. A resting finger that drifts into a
 *    mapped zone never presses it.
 *  - It does not count if it started within edge_px of the panel edge or within center_px of the
 *    vertical centre line (between the left and right halves).
 *  - It must stay down hold_ms before it counts. A brush shorter than that never presses.
 *  - If it moves more than travel_px from its start before hold_ms has passed, it never counts
 *    (a palm sliding on).
 * There is no "ignore everything when N fingers are down" rule: resting fingers are the normal
 * grip, so that rule would block real presses.
 *
 * Settings come from ux0:data/vita-chiaki/rear_touch.txt (key=value lines, see
 * rear_touch_filter_parse). "filter=off" passes every touch through unchanged, as before.
 * No SDK types, so it is tested natively (test/rear_touch_filter_tests.c).
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define REAR_TOUCH_FILTER_MAX_TOUCHES 8

typedef struct rear_touch_filter_config_t {
  bool enabled;
  int hold_ms;    /**< A touch counts after it has been down this long. */
  int edge_px;    /**< Touches starting this close to the panel edge never count. */
  int center_px;  /**< Touches starting this close to the vertical centre line never count. */
  int travel_px;  /**< Moving this far before hold_ms has passed cancels the touch. */
} RearTouchFilterConfig;

/** Defaults: on, 60 ms hold, 120 px edge, 48 px centre strip, 120 px travel. */
RearTouchFilterConfig rear_touch_filter_default_config(void);

/**
 * Reads key=value lines from @p text (length @p len) into @p cfg, starting from what @p cfg
 * already holds. Keys: filter (on/off), hold_ms, edge_px, center_px, travel_px. Unknown keys,
 * blank lines and lines starting with '#' are skipped; values are clamped to sane ranges.
 * Returns the number of settings applied.
 */
int rear_touch_filter_parse(RearTouchFilterConfig *cfg, const char *text, size_t len);

typedef enum rear_touch_state_t {
  REAR_TOUCH_PENDING = 0, /**< Down, not yet held long enough. */
  REAR_TOUCH_LIVE,        /**< Counts. */
  REAR_TOUCH_DEAD,        /**< Never counts (edge, centre, or travelled). */
} RearTouchState;

typedef struct rear_touch_entry_t {
  bool active;
  bool seen;
  uint8_t id;
  RearTouchState state;
  int start_x, start_y;
  uint64_t start_us;
} RearTouchEntry;

typedef struct rear_touch_stats_t {
  uint32_t touches;          /**< Touches seen (each finger once). */
  uint32_t pressed;          /**< Touches that counted. */
  uint32_t dropped_edge;
  uint32_t dropped_center;
  uint32_t dropped_short;    /**< Lifted before hold_ms. */
  uint32_t dropped_travel;
} RearTouchStats;

typedef struct rear_touch_filter_t {
  RearTouchFilterConfig cfg;
  int min_x, min_y, max_x, max_y; /**< Active area of the rear panel, inclusive. */
  RearTouchEntry entry[REAR_TOUCH_FILTER_MAX_TOUCHES];
  RearTouchStats stats;
} RearTouchFilter;

void rear_touch_filter_init(RearTouchFilter *f, const RearTouchFilterConfig *cfg, int min_x,
                            int min_y, int max_x, int max_y);

/** Call once per poll before the touches of that poll. */
void rear_touch_filter_begin(RearTouchFilter *f);

/**
 * Judges one reported touch. Returns true when it counts, and sets *out_x and *out_y to the position
 * to act on: its start position (filter on) or its current position (filter off).
 */
bool rear_touch_filter_judge(RearTouchFilter *f, uint8_t id, int x, int y, uint64_t now_us,
                             int *out_x, int *out_y);

/** Call once per poll after the touches; forgets fingers that lifted. */
void rear_touch_filter_end(RearTouchFilter *f);
