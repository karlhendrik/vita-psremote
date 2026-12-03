// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "session_summary.h"

#include <stdio.h>
#include <string.h>

void session_summary_reset(SessionSummary *s) {
  memset(s, 0, sizeof(*s));
}

static uint32_t clamp_bin(uint32_t v, uint32_t bins) {
  return v < bins ? v : bins - 1;
}

void session_summary_second(SessionSummary *s, uint32_t target_fps, uint32_t incoming_fps,
                            uint32_t display_fps, uint32_t lat_p50_ms, uint32_t lat_p95_ms,
                            uint32_t decode_max_us) {
  if (incoming_fps == 0 || target_fps == 0)
    return;
  s->seconds++;
  if (target_fps > s->target_fps)
    s->target_fps = target_fps;
  if (display_fps + 5 < target_fps)
    s->low_seconds++;
  s->display_sum += display_fps;
  s->incoming_sum += incoming_fps;
  s->display_hist[clamp_bin(display_fps, SESSION_SUMMARY_FPS_BINS)]++;
  s->incoming_hist[clamp_bin(incoming_fps, SESSION_SUMMARY_FPS_BINS)]++;
  if (lat_p50_ms > 0)
    s->lat_p50_hist[clamp_bin(lat_p50_ms, SESSION_SUMMARY_LAT_BINS)]++;
  if (lat_p95_ms > s->lat_p95_max)
    s->lat_p95_max = lat_p95_ms;
  if (decode_max_us > s->decode_max_us)
    s->decode_max_us = decode_max_us;
}

/* Value at fraction num/den of the sorted samples (0/100 = min, 5/100 = p5, 50/100 = median). */
static uint32_t hist_quantile(const uint32_t *h, uint32_t bins, uint32_t num, uint32_t den) {
  uint64_t total = 0;
  for (uint32_t i = 0; i < bins; i++)
    total += h[i];
  if (total == 0)
    return 0;
  uint64_t want = (total * num) / den; /* 0-based rank */
  uint64_t seen = 0;
  for (uint32_t i = 0; i < bins; i++) {
    seen += h[i];
    if (seen > want)
      return i;
  }
  return bins - 1;
}

size_t session_summary_format(const SessionSummary *s, const SessionSummaryEnd *e, char *buf,
                              size_t cap) {
  if (s->seconds == 0 || cap == 0)
    return 0;
  uint32_t n = s->seconds;
  uint32_t disp_x10 = (uint32_t)((s->display_sum * 10 + n / 2) / n);
  uint32_t inc_x10 = (uint32_t)((s->incoming_sum * 10 + n / 2) / n);
  uint32_t low_x10 = (uint32_t)(((uint64_t)s->low_seconds * 1000 + n / 2) / n);
  int len = snprintf(
      buf, cap,
      "%s dur=%us %dx%d %ukbps target=%ufps | shown avg=%u.%u p5=%u min=%u | arrived avg=%u.%u "
      "p5=%u | low_s=%u (%u.%u%%) freezes=%u | missing_ref=%u corrupt=%u fec_fail=%u "
      "decq_drops=%u | latency p50=%ums worst_p95=%ums decode_max=%u.%ums | rear touches=%u "
      "pressed=%u edge=%u center=%u short=%u slid=%u | fastreport=%s build=%s\n",
      e->when ? e->when : "-", n, e->width, e->height, e->bitrate_kbps, s->target_fps,
      disp_x10 / 10, disp_x10 % 10, hist_quantile(s->display_hist, SESSION_SUMMARY_FPS_BINS, 5, 100),
      hist_quantile(s->display_hist, SESSION_SUMMARY_FPS_BINS, 0, 100), inc_x10 / 10, inc_x10 % 10,
      hist_quantile(s->incoming_hist, SESSION_SUMMARY_FPS_BINS, 5, 100), s->low_seconds,
      low_x10 / 10, low_x10 % 10, e->freezes, e->missing_ref, e->corrupt_bursts, e->fec_fail,
      e->decode_q_drops, hist_quantile(s->lat_p50_hist, SESSION_SUMMARY_LAT_BINS, 50, 100),
      s->lat_p95_max, s->decode_max_us / 1000, (s->decode_max_us % 1000) / 100, e->rear_touches,
      e->rear_pressed, e->rear_edge, e->rear_center, e->rear_short, e->rear_travel,
      e->fast_report ? "on" : "off", e->version ? e->version : "-");
  if (len < 0)
    return 0;
  if ((size_t)len >= cap) {
    buf[cap - 2] = '\n';
    buf[cap - 1] = '\0';
    return cap - 1;
  }
  return (size_t)len;
}
