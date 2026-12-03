#pragma once

#include <stdbool.h>

void host_metrics_reset_stream(bool preserve_recovery_state);
void host_metrics_update_latency(void);
/* Local (PS Remote Play fork): appends this stream's one-line summary to
 * ux0:data/vita-chiaki/sessions.log from a short-lived low-priority thread. Call when a stream
 * ends, before host_metrics_reset_stream(). */
void host_metrics_write_session_summary(void);
