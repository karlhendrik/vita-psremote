// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

// Native tests for the per-stream summary line (PS Remote Play fork). Run natively:
//
//   cc -std=c99 -Wall -Wextra -I vita/include test/session_summary_tests.c \
//      vita/src/session_summary.c -o /tmp/session_summary_tests && /tmp/session_summary_tests

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "session_summary.h"

int main(void) {
  SessionSummary s;
  session_summary_reset(&s);
  char buf[512];
  SessionSummaryEnd e = {0};
  assert(session_summary_format(&s, &e, buf, sizeof(buf)) == 0);

  session_summary_second(&s, 60, 0, 0, 0, 0, 0); /* not streaming: skipped */
  for (int i = 0; i < 95; i++)
    session_summary_second(&s, 60, 60, 60, 22, 24, 2000);
  for (int i = 0; i < 5; i++)
    session_summary_second(&s, 60, 40, 30, 23, 55, 6700);
  assert(s.seconds == 100 && s.low_seconds == 5);

  e.freezes = 2;
  e.width = 960;
  e.height = 540;
  e.bitrate_kbps = 3500;
  e.fast_report = true;
  e.when = "2026-12-03 05:04Z";
  e.version = "4.2.2";
  size_t n = session_summary_format(&s, &e, buf, sizeof(buf));
  assert(n > 0 && buf[n - 1] == '\n');
  printf("%s", buf);
  assert(strstr(buf, "dur=100s"));
  assert(strstr(buf, "shown avg=58.5 p5=60 min=30"));
  assert(strstr(buf, "low_s=5 (5.0%)"));
  assert(strstr(buf, "latency p50=22ms worst_p95=55ms decode_max=6.7ms"));
  assert(strstr(buf, "fastreport=on"));

  char tiny[16];
  n = session_summary_format(&s, &e, tiny, sizeof(tiny));
  assert(n == sizeof(tiny) - 1 && tiny[n - 1] == '\n');
  printf("session_summary_tests: all passed\n");
  return 0;
}
