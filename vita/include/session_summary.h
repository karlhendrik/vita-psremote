// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
/**
 * @file session_summary.h
 * @brief One line per stream in ux0:data/vita-chiaki/sessions.log (PS Remote Play fork)
 *
 * The per-second numbers (display and incoming fps, latency, decode time) are folded into small
 * histograms while the stream runs, so nothing is allocated and nothing is written until the
 * stream ends. Then one line is formatted and appended by a short-lived low-priority thread, so
 * no streaming thread ever waits on the memory card. Works with logging switched off.
 * No SDK types here, so it is tested natively (test/session_summary_tests.c).
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SESSION_SUMMARY_FPS_BINS 128
#define SESSION_SUMMARY_LAT_BINS 256

typedef struct session_summary_t {
  uint32_t seconds;
  uint32_t target_fps;
  uint32_t low_seconds; /**< display fps more than 5 below target */
  uint64_t display_sum, incoming_sum;
  uint32_t display_hist[SESSION_SUMMARY_FPS_BINS];
  uint32_t incoming_hist[SESSION_SUMMARY_FPS_BINS];
  uint32_t lat_p50_hist[SESSION_SUMMARY_LAT_BINS];
  uint32_t lat_p95_max;
  uint32_t decode_max_us;
} SessionSummary;

/** Counters read once at the end of the stream. */
typedef struct session_summary_end_t {
  uint32_t freezes;
  uint32_t missing_ref;
  uint32_t corrupt_bursts;
  uint32_t fec_fail;
  uint32_t decode_q_drops;
  uint32_t rear_touches, rear_pressed, rear_edge, rear_center, rear_short, rear_travel;
  bool fast_report;
  int width, height;
  uint32_t bitrate_kbps;
  const char *when;    /**< e.g. "2026-12-03 05:04Z", may be NULL */
  const char *version; /**< may be NULL */
} SessionSummaryEnd;

void session_summary_reset(SessionSummary *s);

/** Adds one streaming second. Seconds with no incoming frames are skipped. */
void session_summary_second(SessionSummary *s, uint32_t target_fps, uint32_t incoming_fps,
                            uint32_t display_fps, uint32_t lat_p50_ms, uint32_t lat_p95_ms,
                            uint32_t decode_max_us);

/** Formats the line (ending in '\n') into @p buf. Returns its length, 0 if nothing streamed. */
size_t session_summary_format(const SessionSummary *s, const SessionSummaryEnd *e, char *buf,
                              size_t cap);
