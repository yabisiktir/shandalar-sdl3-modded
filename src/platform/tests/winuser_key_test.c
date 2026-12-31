/* Keys that Windows handles for a game: Space on a focused button, and the
 * original binaries' accelerator tables. */
#include "platform/winuser_compat.h"

#include <stdio.h>
#include <string.h>

#define CHECK(expression) do { if (!(expression)) { \
  fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); return 1; } } while (0)

static int g_commands;
static UINT g_command;

static LRESULT CALLBACK parent_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
  if (message == WM_COMMAND) {
    ++g_commands;
    g_command = LOWORD(wparam);
    return 0;
  }
  return DefWindowProcA(window, message, wparam, lparam);
}

/* Press and release a key on a window, and deliver what that posts. */
static void tap(HWND window, UINT key)
{
  MSG message;
  SendMessageA(window, WM_KEYDOWN, key, 0);
  SendMessageA(window, WM_KEYUP, key, 0);
  while (PeekMessageA(&message, NULL, WM_COMMAND, WM_COMMAND, PM_REMOVE))
    DispatchMessageA(&message);
}

static int accelerator(HWND window, HACCEL table, UINT key)
{
  MSG message;
  memset(&message, 0, sizeof(message));
  message.message = WM_KEYDOWN;
  message.wParam = key;
  g_command = 0;
  return TranslateAcceleratorA(window, table, &message);
}

int main(void)
{
  WNDCLASSA window_class;
  HWND parent, button, check, radio_a, radio_b;
  HACCEL duel, deck;
  MSG message;

  memset(&window_class, 0, sizeof(window_class));
  window_class.lpfnWndProc = parent_proc;
  window_class.lpszClassName = "KeyTest";
  CHECK(RegisterClassA(&window_class));
  parent = CreateWindowExA(0, "KeyTest", "", WS_VISIBLE, 0, 0, 200, 200, NULL, NULL, NULL, NULL);
  CHECK(parent);
  button = CreateWindowExA(0, "BUTTON", "OK", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                           0, 0, 20, 20, parent, (HMENU)1, NULL, NULL);
  check = CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                          0, 20, 20, 20, parent, (HMENU)2, NULL, NULL);
  radio_a = CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_VISIBLE | WS_GROUP | BS_AUTORADIOBUTTON,
                            0, 40, 20, 20, parent, (HMENU)3, NULL, NULL);
  radio_b = CreateWindowExA(0, "BUTTON", "", WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON,
                            0, 60, 20, 20, parent, (HMENU)4, NULL, NULL);
  CHECK(button && check && radio_a && radio_b);

  tap(button, VK_SPACE);
  CHECK(g_commands == 1 && g_command == 1);

  /* A release whose press went elsewhere does nothing. */
  SendMessageA(button, WM_KEYUP, VK_SPACE, 0);
  CHECK(!PeekMessageA(&message, NULL, WM_COMMAND, WM_COMMAND, PM_REMOVE));

  tap(check, VK_SPACE);
  CHECK(g_commands == 2 && SendMessageA(check, BM_GETCHECK, 0, 0) == BST_CHECKED);
  tap(radio_a, VK_SPACE);
  tap(radio_b, VK_SPACE);
  CHECK(SendMessageA(radio_a, BM_GETCHECK, 0, 0) == BST_UNCHECKED);
  CHECK(SendMessageA(radio_b, BM_GETCHECK, 0, 0) == BST_CHECKED);

  /* Behind a modal dialog the owner is disabled. */
  g_commands = 0;
  EnableWindow(parent, FALSE);
  tap(button, VK_SPACE);
  CHECK(g_commands == 0);
  /* The dialog's own buttons still press. */
  {
    HWND dialog = shandalar_win32_create_dialog(NULL, parent, "", 0, 0, 100, 100);
    HWND inside = CreateWindowExA(0, "BUTTON", "OK", WS_CHILD | WS_VISIBLE, 0, 0, 20, 20,
                                  dialog, (HMENU)5, NULL, NULL);
    CHECK(dialog && inside);
    ShowWindow(dialog, SW_SHOW);
    SendMessageA(inside, WM_KEYDOWN, VK_SPACE, 0);
    SendMessageA(inside, WM_KEYUP, VK_SPACE, 0);
    CHECK(PeekMessageA(&message, NULL, WM_COMMAND, WM_COMMAND, PM_REMOVE) &&
          message.hwnd == dialog && LOWORD(message.wParam) == 5);
    CHECK(DestroyWindow(dialog));
  }
  EnableWindow(parent, TRUE);

  duel = LoadAcceleratorsA(NULL, MAKEINTRESOURCEA(111));
  deck = LoadAcceleratorsA(NULL, MAKEINTRESOURCEA(102));
  CHECK(duel && deck && duel != deck);
  CHECK(accelerator(parent, deck, VK_F2) && g_command == 4001);
  CHECK(!accelerator(parent, deck, 'T'));
  CHECK(accelerator(parent, duel, 'T') && g_command == 611);
  CHECK(accelerator(parent, duel, VK_F2) && g_command == 620);

  CHECK(DestroyWindow(parent));
  shandalar_win32_reset();
  return 0;
}
