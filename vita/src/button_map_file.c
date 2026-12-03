// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "button_map_file.h"

#include <ctype.h>
#include <string.h>

const char BUTTON_MAP_FILE_TEMPLATE[] =
    "# PS Remote Play button map. One \"vita input = dualsense output\" per line.\n"
    "# Read when a stream starts; it overrides the controller preset chosen in Settings.\n"
    "# Set enabled = no (or delete this file and restart) to use the preset alone.\n"
    "# Inputs: L R select+start left+square right+circle\n"
    "#   front_ul front_ur front_ll front_lr front_center front_left front_right front_any\n"
    "#   rear_any rear_left_l1 rear_right_r1\n"
    "#   front_rXcY rear_rXcY (row X 0-2 top to bottom, column Y 0-5 left to right)\n"
    "#   front_colY rear_colY (all three rows of column Y)\n"
    "# Outputs: up down left right triangle circle cross square share options ps touchpad\n"
    "#   l1 r1 l2 r2 l3 r3 none\n"
    "# Face buttons, d-pad, sticks, Select (share) and Start (options) are fixed.\n"
    "# The rear panel ignores resting fingers: see rear_touch.txt.\n"
    "\n"
    "enabled = yes\n"
    "\n"
    "# Shoulder buttons are the triggers; L1/R1 on the front top corners.\n"
    "L = l2\n"
    "R = r2\n"
    "front_ul = l1\n"
    "front_ur = r1\n"
    "front_ll = l3\n"
    "front_lr = r3\n"
    "front_center = touchpad\n"
    "select+start = ps\n"
    "\n"
    "# Rear: the two middle columns give L1 (left) and R1 (right). Outer columns are where the\n"
    "# hands rest, so they do nothing.\n"
    "rear_col2 = l1\n"
    "rear_col3 = r1\n";

typedef struct name_val_t {
  const char *name;
  int val;
} NameVal;

static const NameVal k_inputs[] = {
    {"l", VITAKI_CTRL_IN_L1},
    {"r", VITAKI_CTRL_IN_R1},
    {"select+start", VITAKI_CTRL_IN_SELECT_START},
    {"left+square", VITAKI_CTRL_IN_LEFT_SQUARE},
    {"right+circle", VITAKI_CTRL_IN_RIGHT_CIRCLE},
    {"rear_any", VITAKI_CTRL_IN_REARTOUCH_ANY},
    {"rear_left_l1", VITAKI_CTRL_IN_REARTOUCH_LEFT_L1},
    {"rear_right_r1", VITAKI_CTRL_IN_REARTOUCH_RIGHT_R1},
    {"front_ul", VITAKI_CTRL_IN_FRONTTOUCH_UL_ARC},
    {"front_ur", VITAKI_CTRL_IN_FRONTTOUCH_UR_ARC},
    {"front_ll", VITAKI_CTRL_IN_FRONTTOUCH_LL_ARC},
    {"front_lr", VITAKI_CTRL_IN_FRONTTOUCH_LR_ARC},
    {"front_left", VITAKI_CTRL_IN_FRONTTOUCH_LEFT},
    {"front_right", VITAKI_CTRL_IN_FRONTTOUCH_RIGHT},
    {"front_center", VITAKI_CTRL_IN_FRONTTOUCH_CENTER},
    {"front_any", VITAKI_CTRL_IN_FRONTTOUCH_ANY},
};

static const NameVal k_outputs[] = {
    {"up", VITAKI_CTRL_OUT_UP},
    {"down", VITAKI_CTRL_OUT_DOWN},
    {"left", VITAKI_CTRL_OUT_LEFT},
    {"right", VITAKI_CTRL_OUT_RIGHT},
    {"triangle", VITAKI_CTRL_OUT_TRIANGLE},
    {"circle", VITAKI_CTRL_OUT_CIRCLE},
    {"cross", VITAKI_CTRL_OUT_CROSS},
    {"square", VITAKI_CTRL_OUT_SQUARE},
    {"share", VITAKI_CTRL_OUT_SHARE},
    {"options", VITAKI_CTRL_OUT_OPTIONS},
    {"ps", VITAKI_CTRL_OUT_PS},
    {"touchpad", VITAKI_CTRL_OUT_TOUCHPAD},
    {"l1", VITAKI_CTRL_OUT_L1},
    {"r1", VITAKI_CTRL_OUT_R1},
    {"l2", VITAKI_CTRL_OUT_L2},
    {"r2", VITAKI_CTRL_OUT_R2},
    {"l3", VITAKI_CTRL_OUT_L3},
    {"r3", VITAKI_CTRL_OUT_R3},
    {"none", VITAKI_CTRL_OUT_NONE},
};

static bool lookup(const NameVal *t, size_t n, const char *name, int *out) {
  for (size_t i = 0; i < n; i++) {
    if (strcmp(t[i].name, name) == 0) {
      *out = t[i].val;
      return true;
    }
  }
  return false;
}

/* Fills ins[] with the inputs @p name stands for; returns how many (0 = unknown). */
static int resolve_inputs(const char *name, int ins[3]) {
  int v;
  if (lookup(k_inputs, sizeof(k_inputs) / sizeof(k_inputs[0]), name, &v)) {
    ins[0] = v;
    return 1;
  }
  bool rear = strncmp(name, "rear_", 5) == 0;
  bool front = strncmp(name, "front_", 6) == 0;
  if (!rear && !front)
    return 0;
  const char *p = name + (rear ? 5 : 6);
  int base = rear ? VITAKI_CTRL_IN_REARTOUCH_GRID_START : VITAKI_CTRL_IN_FRONTTOUCH_GRID_START;
  int cols = rear ? VITAKI_REAR_TOUCH_GRID_COLS : VITAKI_FRONT_TOUCH_GRID_COLS;
  int rows = rear ? VITAKI_REAR_TOUCH_GRID_ROWS : VITAKI_FRONT_TOUCH_GRID_ROWS;
  if (p[0] == 'r' && isdigit((unsigned char)p[1]) && p[2] == 'c' &&
      isdigit((unsigned char)p[3]) && p[4] == '\0') {
    int row = p[1] - '0', col = p[3] - '0';
    if (row >= rows || col >= cols)
      return 0;
    ins[0] = base + row * cols + col;
    return 1;
  }
  if (strncmp(p, "col", 3) == 0 && isdigit((unsigned char)p[3]) && p[4] == '\0') {
    int col = p[3] - '0';
    if (col >= cols)
      return 0;
    for (int row = 0; row < rows; row++)
      ins[row] = base + row * cols + col;
    return rows;
  }
  return 0;
}

static void set_one(VitakiCtrlMapInfo *vcmi, int in, int out) {
  if (in <= VITAKI_CTRL_IN_NONE || in >= VITAKI_CTRL_IN_COUNT)
    return;
  vcmi->in_out_btn[in] = out;
  if (out == VITAKI_CTRL_OUT_L2)
    vcmi->in_l2 = in;
  else if (vcmi->in_l2 == in)
    vcmi->in_l2 = VITAKI_CTRL_IN_NONE;
  if (out == VITAKI_CTRL_OUT_R2)
    vcmi->in_r2 = in;
  else if (vcmi->in_r2 == in)
    vcmi->in_r2 = VITAKI_CTRL_IN_NONE;
}

/* Copies [p, e) trimmed and lower-cased into buf; returns false if it does not fit or is empty. */
static bool take(const char *p, const char *e, char *buf, size_t cap) {
  while (p < e && isspace((unsigned char)*p))
    p++;
  while (e > p && isspace((unsigned char)e[-1]))
    e--;
  size_t n = (size_t)(e - p);
  if (n == 0 || n >= cap)
    return false;
  for (size_t i = 0; i < n; i++)
    buf[i] = (char)tolower((unsigned char)p[i]);
  buf[n] = '\0';
  return true;
}

ButtonMapFileResult button_map_file_apply(VitakiCtrlMapInfo *vcmi, const char *text, size_t len) {
  ButtonMapFileResult r = {.enabled = true};
  /* Changes go to a copy, kept only if the file is not switched off. */
  VitakiCtrlMapInfo scratch = *vcmi;
  int pending_applied = 0, bad = 0, first_bad = 0, line_no = 0;
  size_t i = 0;
  while (i < len) {
    size_t end = i;
    while (end < len && text[end] != '\n')
      end++;
    const char *p = text + i, *e = text + end;
    i = end + 1;
    line_no++;
    char *hash = memchr(p, '#', (size_t)(e - p));
    if (hash)
      e = hash;
    const char *eq = memchr(p, '=', (size_t)(e - p));
    char key[24], val[24];
    if (!eq) {
      if (take(p, e, key, sizeof(key))) {
        bad++;
        if (!first_bad)
          first_bad = line_no;
      }
      continue;
    }
    if (!take(p, eq, key, sizeof(key)) || !take(eq + 1, e, val, sizeof(val))) {
      bad++;
      if (!first_bad)
        first_bad = line_no;
      continue;
    }
    if (strcmp(key, "enabled") == 0) {
      if (strcmp(val, "no") == 0 || strcmp(val, "off") == 0 || strcmp(val, "0") == 0)
        r.enabled = false;
      continue;
    }
    int ins[3], out;
    int n = resolve_inputs(key, ins);
    if (n == 0 || !lookup(k_outputs, sizeof(k_outputs) / sizeof(k_outputs[0]), val, &out)) {
      bad++;
      if (!first_bad)
        first_bad = line_no;
      continue;
    }
    for (int k = 0; k < n; k++)
      set_one(&scratch, ins[k], out);
    pending_applied++;
  }
  r.bad_lines = bad;
  r.first_bad_line = first_bad;
  if (r.enabled) {
    *vcmi = scratch;
    r.applied = pending_applied;
  }
  return r;
}
