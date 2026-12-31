#include "platform/winuser_compat.h"
#include "platform/file_io.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct ControlItem {
  char *text;
  LPARAM data;
  BOOL selected;
} ControlItem;

typedef struct ControlState {
  struct ControlState *next;
  HWND window;
  ControlItem *items;
  size_t count;
  size_t capacity;
  int current;
  int top;
  UINT check;
  BOOL space_held;
  UINT text_limit;
  int updown_min;
  int updown_max;
  int updown_position;
} ControlState;

static ControlState *g_controls;

static char *copy_text(const char *text)
{
  size_t size = strlen(text ? text : "") + 1;
  char *copy = (char *)malloc(size);
  if (copy)
    memcpy(copy, text ? text : "", size);
  return copy;
}

static ControlState *get_state(HWND window, BOOL create)
{
  ControlState *state;
  for (state = g_controls; state; state = state->next)
    if (state->window == window)
      return state;
  if (!create)
    return NULL;
  state = (ControlState *)calloc(1, sizeof(*state));
  if (!state)
    return NULL;
  state->window = window;
  state->current = -1;
  state->next = g_controls;
  g_controls = state;
  return state;
}

static BOOL reserve_items(ControlState *state, size_t needed)
{
  ControlItem *items;
  size_t capacity;
  if (needed <= state->capacity)
    return TRUE;
  capacity = state->capacity ? state->capacity * 2 : 16;
  while (capacity < needed)
    capacity *= 2;
  items = (ControlItem *)realloc(state->items, capacity * sizeof(*items));
  if (!items)
    return FALSE;
  memset(items + state->capacity, 0, (capacity - state->capacity) * sizeof(*items));
  state->items = items;
  state->capacity = capacity;
  return TRUE;
}

static LRESULT insert_item(ControlState *state, int index, LPCSTR text)
{
  if (index < 0 || (size_t)index > state->count)
    index = (int)state->count;
  if (!reserve_items(state, state->count + 1))
    return -1;
  memmove(&state->items[index + 1], &state->items[index],
          (state->count - (size_t)index) * sizeof(*state->items));
  memset(&state->items[index], 0, sizeof(state->items[index]));
  state->items[index].text = copy_text(text);
  if (!state->items[index].text)
    return -1;
  ++state->count;
  return index;
}

static void clear_items(ControlState *state)
{
  size_t i;
  for (i = 0; i < state->count; ++i)
    free(state->items[i].text);
  state->count = 0;
  state->current = -1;
  state->top = 0;
}

static BOOL valid_index(ControlState *state, WPARAM index)
{
  return state && (size_t)index < state->count;
}

static int sorted_insert_index(ControlState *state, LPCSTR text)
{
  size_t first = 0, last = state->count;
  const char *candidate = text ? text : "";
  /* Insert after equal names, matching the original stable ordering.  Large
     card pickers must not scan every preceding item for each insertion. */
  while (first < last) {
    size_t middle = first + (last - first) / 2;
    if (SDL_strcasecmp(candidate, state->items[middle].text) < 0)
      last = middle;
    else
      first = middle + 1;
  }
  return (int)first;
}

static int set_updown_position(ControlState *state, HWND window, int position)
{
  HWND buddy;
  char text[32];
  if (position < state->updown_min)
    position = state->updown_min;
  if (position > state->updown_max)
    position = state->updown_max;
  state->updown_position = position;
  buddy = GetWindow(window, GW_HWNDNEXT);
  if (buddy) {
    SDL_snprintf(text, sizeof(text), "%d", position);
    SetWindowTextA(buddy, text);
  }
  return position;
}

static BOOL read_updown_buddy(ControlState *state, HWND window)
{
  HWND buddy = GetWindow(window, GW_HWNDNEXT);
  char text[32];
  char *end;
  long position;
  if (!buddy)
    return TRUE;
  GetWindowTextA(buddy, text, sizeof(text));
  errno = 0;
  position = strtol(text, &end, 10);
  if (text == end || *end != '\0' || errno == ERANGE ||
      position < state->updown_min || position > state->updown_max ||
      position < INT_MIN || position > INT_MAX)
    return FALSE;
  state->updown_position = (int)position;
  return TRUE;
}

/* Unchecks the rest of the radio button's group: the controls from the one
 * with WS_GROUP up to, not including, the next with it. */
static void check_auto_radio_group(HWND window)
{
  HWND group = window;
  HWND candidate;
  while (!(GetWindowLongA(group, GWL_STYLE) & WS_GROUP) &&
         (candidate = GetWindow(group, GW_HWNDNEXT)) != NULL)
    group = candidate;
  for (candidate = group; candidate; candidate = GetWindow(candidate, GW_HWNDPREV)) {
    char sibling_class[32] = {0};
    if (candidate != group && (GetWindowLongA(candidate, GWL_STYLE) & WS_GROUP))
      break;
    GetClassNameA(candidate, sibling_class, sizeof(sibling_class));
    if (SDL_strcasecmp(sibling_class, "BUTTON") == 0 &&
        (GetWindowLongA(candidate, GWL_STYLE) & BS_TYPEMASK) == BS_AUTORADIOBUTTON)
      SendMessageA(candidate, BM_SETCHECK,
                   candidate == window ? BST_CHECKED : BST_UNCHECKED, 0);
  }
}

/* What a click does to a button: check boxes and radio buttons change, and the
 * parent hears BN_CLICKED. */
static void click_button(HWND window)
{
  const LONG type = GetWindowLongA(window, GWL_STYLE) & BS_TYPEMASK;
  HWND parent = GetParent(window);
  HWND ancestor;
  if (!IsWindowVisible(window))
    return;
  /* The focus can stay on a button behind a modal dialog; it must not press.
   * A button in a dialog is judged up to that dialog only: the window the
   * dialog is over is disabled the whole time the dialog is up. */
  for (ancestor = window; ancestor; ancestor = GetParent(ancestor)) {
    char name[16] = "";
    if (!IsWindowEnabled(ancestor))
      return;
    GetClassNameA(ancestor, name, sizeof(name));
    if (strcmp(name, "#32770") == 0)
      break;
  }
  if (type == BS_AUTOCHECKBOX)
    SendMessageA(window, BM_SETCHECK,
                 SendMessageA(window, BM_GETCHECK, 0, 0) == BST_CHECKED ? BST_UNCHECKED
                                                                        : BST_CHECKED,
                 0);
  else if (type == BS_AUTORADIOBUTTON)
    check_auto_radio_group(window);
  if (parent)
    PostMessageA(parent, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(window), BN_CLICKED),
                 (LPARAM)window);
}

LRESULT shandalar_control_message(HWND window, UINT message, WPARAM wparam,
                                 LPARAM lparam, BOOL *handled)
{
  char class_name[32];
  ControlState *state;
  BOOL is_list;
  BOOL is_combo;
  *handled = FALSE;
  if (!GetClassNameA(window, class_name, sizeof(class_name)))
    return 0;
  is_list = SDL_strcasecmp(class_name, "LISTBOX") == 0;
  is_combo = SDL_strcasecmp(class_name, "COMBOBOX") == 0;
  if (SDL_strcasecmp(class_name, "msctls_updown32") == 0) {
    state = get_state(window, TRUE);
    switch (message) {
    case WM_USER + 101:
      state->updown_max = (short)LOWORD(lparam);
      state->updown_min = (short)HIWORD(lparam);
      *handled = TRUE;
      return 0;
    case WM_USER + 102:
      *handled = TRUE;
      return MAKELONG(state->updown_max, state->updown_min);
    case WM_USER + 103:
      *handled = TRUE;
      return set_updown_position(state, window, (short)LOWORD(lparam));
    case WM_USER + 104:
      {
        BOOL valid = read_updown_buddy(state, window);
        *handled = TRUE;
        return MAKELONG(state->updown_position, valid ? 0 : 1);
      }
    case UDM_SETRANGE32:
      state->updown_min = (int)wparam;
      state->updown_max = (int)lparam;
      *handled = TRUE;
      return 0;
    case UDM_GETRANGE32:
      if (wparam) *(int *)wparam = state->updown_min;
      if (lparam) *(int *)lparam = state->updown_max;
      *handled = TRUE;
      return 0;
    case UDM_SETPOS32:
      *handled = TRUE;
      return set_updown_position(state, window, (int)lparam);
    case UDM_GETPOS32:
      {
        BOOL valid = read_updown_buddy(state, window);
        if (lparam) *(BOOL *)lparam = !valid;
        *handled = TRUE;
        return state->updown_position;
      }
    default:
      return 0;
    }
  }
  if (SDL_strcasecmp(class_name, "BUTTON") == 0) {
    state = get_state(window, TRUE);
    /* As on Windows, Space presses the focused button when it is released. */
    if ((message == WM_KEYDOWN || message == WM_KEYUP) && wparam == VK_SPACE) {
      const BOOL held = state->space_held;
      *handled = TRUE;
      state->space_held = message == WM_KEYDOWN;
      if (message == WM_KEYUP && held)
        click_button(window);
      return 0;
    }
    if (message == WM_KILLFOCUS)
      state->space_held = FALSE;
    if (message == BM_CLICK) {
      *handled = TRUE;
      click_button(window);
      return 0;
    }
    if (message == BM_SETCHECK) {
      *handled = TRUE;
      state->check = (UINT)wparam;
      return 0;
    }
    if (message == BM_GETCHECK) {
      *handled = TRUE;
      return state->check;
    }
    if (message == BM_SETSTYLE) {
      /* The low word is the button style (BS_*); the rest is kept. */
      LONG window_style = GetWindowLongA(window, GWL_STYLE);
      *handled = TRUE;
      SetWindowLongA(window, GWL_STYLE,
                     (window_style & ~0xffffL) | (LONG)(wparam & 0xffff));
      if (lparam)
        InvalidateRect(window, NULL, TRUE);
      return 0;
    }
    return 0;
  }
  if (SDL_strcasecmp(class_name, "EDIT") == 0 && message == EM_LIMITTEXT) {
    *handled = TRUE;
    get_state(window, TRUE)->text_limit = (UINT)wparam;
    return 0;
  }
  if (!is_list && !is_combo)
    return 0;
  /* A list box ignores combo-box messages (CB_*, 0x140-0x15f) as on
   * Windows; Magic.exe's deck lists send CB_ADDSTRING to GetDlgItem(hwnd, 0),
   * which is its temporary LB_DIR list box. */
  if (is_list && message >= 0x0140 && message <= 0x015f)
    return 0;

  state = get_state(window, TRUE);
  switch (message) {
  case LB_ADDSTRING:
  case CB_ADDSTRING:
    *handled = TRUE;
    if ((is_list && (GetWindowLongA(window, GWL_STYLE) & LBS_SORT)) ||
        (is_combo && (GetWindowLongA(window, GWL_STYLE) & CBS_SORT)))
      return insert_item(state, sorted_insert_index(state, (LPCSTR)lparam),
                         (LPCSTR)lparam);
    return insert_item(state, (int)state->count, (LPCSTR)lparam);
  case LB_INSERTSTRING:
  case CB_INSERTSTRING:
    *handled = TRUE;
    return insert_item(state, (int)wparam, (LPCSTR)lparam);
  case LB_DELETESTRING:
  case CB_DELETESTRING:
    *handled = TRUE;
    if (!valid_index(state, wparam)) return -1;
    free(state->items[wparam].text);
    memmove(&state->items[wparam], &state->items[wparam + 1],
            (state->count - (size_t)wparam - 1) * sizeof(*state->items));
    --state->count;
    if (state->current >= (int)state->count) state->current = (int)state->count - 1;
    return (LRESULT)state->count;
  case LB_RESETCONTENT:
  case CB_RESETCONTENT:
    *handled = TRUE;
    clear_items(state);
    return 0;
  case LB_GETCOUNT:
  case CB_GETCOUNT:
    *handled = TRUE;
    return (LRESULT)state->count;
  case LB_SETCURSEL:
  case CB_SETCURSEL:
    *handled = TRUE;
    state->current = valid_index(state, wparam) ? (int)wparam : -1;
    return state->current;
  case LB_GETCURSEL:
  case CB_GETCURSEL:
    *handled = TRUE;
    return state->current;
  case LB_SELECTSTRING:
  case CB_SELECTSTRING: {
    /* The next item after wparam (-1: from the first) that begins with the
     * text, wrapping around; without one the selection stays. */
    const char *prefix = (const char *)lparam;
    const size_t length = prefix ? strlen(prefix) : 0;
    const int start = (int)wparam;
    size_t i;
    *handled = TRUE;
    if (!prefix)
      return -1;
    for (i = 0; i < state->count; ++i) {
      const size_t index =
          (size_t)((start < 0 ? 0 : start + 1) + (int)i) % state->count;
      if (SDL_strncasecmp(state->items[index].text, prefix, length) == 0) {
        state->current = (int)index;
        return state->current;
      }
    }
    return -1;
  }
  case LB_GETSEL:
    *handled = TRUE;
    return valid_index(state, wparam) ? state->items[wparam].selected : -1;
  case LB_GETTEXT:
  case CB_GETLBTEXT:
    *handled = TRUE;
    if (!valid_index(state, wparam) || !lparam) return -1;
    strcpy((char *)lparam, state->items[wparam].text);
    return (LRESULT)strlen(state->items[wparam].text);
  case LB_GETITEMDATA:
  case CB_GETITEMDATA:
    *handled = TRUE;
    return valid_index(state, wparam) ? state->items[wparam].data : -1;
  case LB_SETITEMDATA:
  case CB_SETITEMDATA:
    *handled = TRUE;
    if (!valid_index(state, wparam)) return -1;
    state->items[wparam].data = lparam;
    return 0;
  case LB_SETSEL:
    *handled = TRUE;
    if (!valid_index(state, lparam)) return -1;
    state->items[lparam].selected = wparam != 0;
    return 0;
  case LB_GETSELITEMS: {
    int *indices = (int *)lparam;
    int copied = 0;
    size_t i;
    *handled = TRUE;
    for (i = 0; i < state->count && copied < (int)wparam; ++i)
      if (state->items[i].selected)
        indices[copied++] = (int)i;
    return copied;
  }
  case LB_SETTOPINDEX:
    *handled = TRUE;
    state->top = valid_index(state, wparam) ? (int)wparam : 0;
    return 0;
  case LB_GETTOPINDEX:
    *handled = TRUE;
    return state->top;
  case LB_SETCARETINDEX:
    *handled = TRUE;
    state->current = valid_index(state, wparam) ? (int)wparam : -1;
    return 0;
  case LB_SETITEMHEIGHT:
    *handled = TRUE;
    return 0;
  case LB_DIR:
  case CB_DIR:
    {
      /* Files matching the wildcard in lparam (asset folder and mod ZIP),
       * by name without the directory, like the Win32 controls. Directory
       * and drive entries (DDL_* flags in wparam) are not listed. */
      ShandalarFileList files;
      BOOL sorted = (is_list && (GetWindowLongA(window, GWL_STYLE) & LBS_SORT)) ||
                    (is_combo && (GetWindowLongA(window, GWL_STYLE) & CBS_SORT));
      LRESULT last = -1;
      size_t i;
      *handled = TRUE;
      if (!lparam || !shandalar_list_files((LPCSTR)lparam, &files))
        return -1; /* LB_ERR */
      for (i = 0; i < files.count; ++i) {
        const char *name = files.names[i];
        const char *slash = SDL_strrchr(name, '/');
        const char *backslash = SDL_strrchr(name, '\\');
        if (slash || backslash)
          name = (slash > backslash ? slash : backslash) + 1;
        last = insert_item(state, sorted ? sorted_insert_index(state, name)
                                         : (int)state->count, name);
      }
      shandalar_free_file_list(&files);
      return last;
    }
  default:
    return 0;
  }
}

void shandalar_controls_reset(void)
{
  while (g_controls) {
    ControlState *next = g_controls->next;
    clear_items(g_controls);
    free(g_controls->items);
    free(g_controls);
    g_controls = next;
  }
}
