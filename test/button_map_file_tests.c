// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

// Native tests for the editable button map file (PS Remote Play fork). Run natively:
//
//   cc -std=c99 -Wall -Wextra -I vita/include -I lib/include test/button_map_file_tests.c \
//      vita/src/button_map_file.c -o /tmp/button_map_file_tests && /tmp/button_map_file_tests

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "button_map_file.h"

static VitakiCtrlMapInfo blank(void) {
  VitakiCtrlMapInfo v;
  memset(&v, 0, sizeof(v));
  v.did_init = true;
  return v;
}

static void test_template_is_karls_layout(void) {
  VitakiCtrlMapInfo v = blank();
  ButtonMapFileResult r =
      button_map_file_apply(&v, BUTTON_MAP_FILE_TEMPLATE, strlen(BUTTON_MAP_FILE_TEMPLATE));
  assert(r.enabled && r.bad_lines == 0 && r.applied == 10);
  assert(v.in_l2 == VITAKI_CTRL_IN_L1 && v.in_out_btn[VITAKI_CTRL_IN_L1] == VITAKI_CTRL_OUT_L2);
  assert(v.in_r2 == VITAKI_CTRL_IN_R1 && v.in_out_btn[VITAKI_CTRL_IN_R1] == VITAKI_CTRL_OUT_R2);
  assert(v.in_out_btn[VITAKI_CTRL_IN_FRONTTOUCH_UL_ARC] == VITAKI_CTRL_OUT_L1);
  assert(v.in_out_btn[VITAKI_CTRL_IN_FRONTTOUCH_LR_ARC] == VITAKI_CTRL_OUT_R3);
  assert(v.in_out_btn[VITAKI_CTRL_IN_FRONTTOUCH_CENTER] == VITAKI_CTRL_OUT_TOUCHPAD);
  assert(v.in_out_btn[VITAKI_CTRL_IN_SELECT_START] == VITAKI_CTRL_OUT_PS);
  /* same rear slots as chiaki.toml custom map 1: 43/49/55 -> L1, 44/50/56 -> R1 */
  assert(VITAKI_CTRL_IN_REARTOUCH_GRID_R0C2 == 43);
  for (int row = 0; row < 3; row++) {
    assert(v.in_out_btn[43 + row * 6] == VITAKI_CTRL_OUT_L1);
    assert(v.in_out_btn[44 + row * 6] == VITAKI_CTRL_OUT_R1);
    assert(v.in_out_btn[41 + row * 6] == VITAKI_CTRL_OUT_NONE);
  }
}

static void test_disabled_changes_nothing(void) {
  VitakiCtrlMapInfo v = blank();
  const char *t = "L = l2\nenabled = no\n";
  ButtonMapFileResult r = button_map_file_apply(&v, t, strlen(t));
  assert(!r.enabled && r.applied == 0);
  assert(v.in_l2 == 0 && v.in_out_btn[VITAKI_CTRL_IN_L1] == 0);
}

static void test_bad_lines_and_l2_move(void) {
  VitakiCtrlMapInfo v = blank();
  const char *t = "L = l2\n  R=  R2  # trailing comment\nrear_r3c0 = l1\nfoo\nrear_r1c2 = zz\n"
                  "L = l1\n";
  ButtonMapFileResult r = button_map_file_apply(&v, t, strlen(t));
  assert(r.applied == 3 && r.bad_lines == 3 && r.first_bad_line == 3);
  assert(v.in_l2 == VITAKI_CTRL_IN_NONE); /* L moved from l2 to l1 */
  assert(v.in_out_btn[VITAKI_CTRL_IN_L1] == VITAKI_CTRL_OUT_L1);
  assert(v.in_r2 == VITAKI_CTRL_IN_R1);
}

int main(void) {
  test_template_is_karls_layout();
  test_disabled_changes_nothing();
  test_bad_lines_and_l2_move();
  printf("button_map_file_tests: all passed\n");
  return 0;
}
