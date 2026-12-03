// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "rear_touch_filter.h"

#include <stdlib.h>
#include <string.h>

RearTouchFilterConfig rear_touch_filter_default_config(void) {
  RearTouchFilterConfig c;
  c.enabled = true;
  c.hold_ms = 60;
  c.edge_px = 120;
  c.center_px = 48;
  c.travel_px = 120;
  return c;
}

static int clampi(int v, int lo, int hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

static bool key_is(const char *k, size_t klen, const char *want) {
  return strlen(want) == klen && memcmp(k, want, klen) == 0;
}

int rear_touch_filter_parse(RearTouchFilterConfig *cfg, const char *text, size_t len) {
  int applied = 0;
  size_t i = 0;
  while (i < len) {
    size_t line_end = i;
    while (line_end < len && text[line_end] != '\n')
      line_end++;
    const char *p = text + i;
    const char *e = text + line_end;
    i = line_end + 1;
    while (p < e && (*p == ' ' || *p == '\t'))
      p++;
    while (e > p && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r'))
      e--;
    if (p >= e || *p == '#')
      continue;
    const char *eq = memchr(p, '=', (size_t)(e - p));
    if (!eq)
      continue;
    const char *k_end = eq;
    while (k_end > p && (k_end[-1] == ' ' || k_end[-1] == '\t'))
      k_end--;
    const char *v = eq + 1;
    while (v < e && (*v == ' ' || *v == '\t'))
      v++;
    size_t klen = (size_t)(k_end - p);
    size_t vlen = (size_t)(e - v);
    char vbuf[16];
    if (vlen == 0 || vlen >= sizeof(vbuf))
      continue;
    memcpy(vbuf, v, vlen);
    vbuf[vlen] = '\0';
    if (key_is(p, klen, "filter")) {
      if (strcmp(vbuf, "off") == 0 || strcmp(vbuf, "0") == 0) {
        cfg->enabled = false;
        applied++;
      } else if (strcmp(vbuf, "on") == 0 || strcmp(vbuf, "1") == 0) {
        cfg->enabled = true;
        applied++;
      }
      continue;
    }
    char *num_end = NULL;
    long n = strtol(vbuf, &num_end, 10);
    if (num_end == vbuf || *num_end != '\0')
      continue;
    if (key_is(p, klen, "hold_ms")) {
      cfg->hold_ms = clampi((int)n, 0, 500);
    } else if (key_is(p, klen, "edge_px")) {
      cfg->edge_px = clampi((int)n, 0, 400);
    } else if (key_is(p, klen, "center_px")) {
      cfg->center_px = clampi((int)n, 0, 400);
    } else if (key_is(p, klen, "travel_px")) {
      cfg->travel_px = clampi((int)n, 0, 2000);
    } else {
      continue;
    }
    applied++;
  }
  return applied;
}

void rear_touch_filter_init(RearTouchFilter *f, const RearTouchFilterConfig *cfg, int min_x,
                            int min_y, int max_x, int max_y) {
  memset(f, 0, sizeof(*f));
  f->cfg = cfg ? *cfg : rear_touch_filter_default_config();
  f->min_x = min_x;
  f->min_y = min_y;
  f->max_x = max_x > min_x ? max_x : min_x + 1;
  f->max_y = max_y > min_y ? max_y : min_y + 1;
}

void rear_touch_filter_begin(RearTouchFilter *f) {
  for (int i = 0; i < REAR_TOUCH_FILTER_MAX_TOUCHES; i++)
    f->entry[i].seen = false;
}

static bool in_dead_start_zone(const RearTouchFilter *f, int x, int y, bool *edge) {
  const int e = f->cfg.edge_px;
  if (x < f->min_x + e || x > f->max_x - e || y < f->min_y + e || y > f->max_y - e) {
    *edge = true;
    return true;
  }
  const int mid = (f->min_x + f->max_x) / 2;
  if (f->cfg.center_px > 0 && abs(x - mid) < f->cfg.center_px) {
    *edge = false;
    return true;
  }
  return false;
}

bool rear_touch_filter_judge(RearTouchFilter *f, uint8_t id, int x, int y, uint64_t now_us,
                             int *out_x, int *out_y) {
  *out_x = x;
  *out_y = y;
  RearTouchEntry *t = NULL;
  for (int i = 0; i < REAR_TOUCH_FILTER_MAX_TOUCHES; i++) {
    if (f->entry[i].active && f->entry[i].id == id) {
      t = &f->entry[i];
      break;
    }
  }
  if (!t) {
    for (int i = 0; i < REAR_TOUCH_FILTER_MAX_TOUCHES; i++) {
      if (!f->entry[i].active) {
        t = &f->entry[i];
        break;
      }
    }
    if (!t) /* more fingers than slots: never count the extra one */
      return !f->cfg.enabled;
    memset(t, 0, sizeof(*t));
    t->active = true;
    t->id = id;
    t->start_x = x;
    t->start_y = y;
    t->start_us = now_us;
    t->state = REAR_TOUCH_PENDING;
    f->stats.touches++;
    bool edge = false;
    if (f->cfg.enabled && in_dead_start_zone(f, x, y, &edge)) {
      t->state = REAR_TOUCH_DEAD;
      if (edge)
        f->stats.dropped_edge++;
      else
        f->stats.dropped_center++;
    }
  }
  t->seen = true;

  if (!f->cfg.enabled) {
    if (t->state == REAR_TOUCH_PENDING) {
      t->state = REAR_TOUCH_LIVE;
      f->stats.pressed++;
    }
    return true;
  }

  if (t->state == REAR_TOUCH_PENDING) {
    int dx = x - t->start_x, dy = y - t->start_y;
    int travel = f->cfg.travel_px;
    if (dx * dx + dy * dy > travel * travel) {
      t->state = REAR_TOUCH_DEAD;
      f->stats.dropped_travel++;
    } else if (now_us - t->start_us >= (uint64_t)f->cfg.hold_ms * 1000u) {
      t->state = REAR_TOUCH_LIVE;
      f->stats.pressed++;
    }
  }
  if (t->state != REAR_TOUCH_LIVE)
    return false;
  *out_x = t->start_x;
  *out_y = t->start_y;
  return true;
}

void rear_touch_filter_end(RearTouchFilter *f) {
  for (int i = 0; i < REAR_TOUCH_FILTER_MAX_TOUCHES; i++) {
    RearTouchEntry *t = &f->entry[i];
    if (t->active && !t->seen) {
      if (t->state == REAR_TOUCH_PENDING)
        f->stats.dropped_short++;
      t->active = false;
    }
  }
}
