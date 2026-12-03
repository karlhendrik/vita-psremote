// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
/**
 * @file button_map_file.h
 * @brief Editable button mapping file (PS Remote Play fork)
 *
 * ux0:data/vita-chiaki/buttons.txt maps Vita inputs to DualSense outputs, one "input = output"
 * per line, applied on top of the controller preset when a stream starts. The app writes
 * BUTTON_MAP_FILE_TEMPLATE there if the file does not exist. "enabled = no" ignores the file.
 *
 * Inputs: L, R, select+start, left+square, right+circle, front_ul, front_ur, front_ll, front_lr,
 * front_left, front_right, front_center, front_any, rear_any, rear_left_l1, rear_right_r1,
 * front_rXcY and rear_rXcY (row X 0-2 top to bottom, column Y 0-5 left to right), and
 * front_colY / rear_colY for all three rows of a column.
 * Outputs: up, down, left, right, triangle, circle, cross, square, share, options, ps, touchpad,
 * l1, r1, l2, r2, l3, r3, none.
 * No SDK types, so it is tested natively (test/button_map_file_tests.c).
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "controller.h"

/** Result of parsing a mapping file. */
typedef struct button_map_file_result_t {
  bool enabled;   /**< false when the file says "enabled = no" */
  int applied;    /**< lines applied */
  int bad_lines;  /**< lines not understood (skipped) */
  int first_bad_line; /**< 1-based number of the first such line, 0 if none */
} ButtonMapFileResult;

/** Applies the lines of @p text to @p vcmi (unless the file is disabled). */
ButtonMapFileResult button_map_file_apply(VitakiCtrlMapInfo *vcmi, const char *text, size_t len);

/** Written to ux0:data/vita-chiaki/buttons.txt when it does not exist. */
extern const char BUTTON_MAP_FILE_TEMPLATE[];
