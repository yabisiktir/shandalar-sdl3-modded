/* Shared by the iOS host's Objective-C files. */
#import <UIKit/UIKit.h>

/* Runs the main run loop until done(): the game waits on its own thread. */
void shandalar_ios_wait_until(BOOL (^done)(void));
/* What to present a dialog on: the game's view, or a window of our own. */
UIViewController *shandalar_ios_top(void);
/* A dialog is waiting for the player; the game is not frozen then. */
extern volatile int shandalar_ios_waiting;
/* Before the game's window exists: a window to show dialogs in, and away again. */
void shandalar_ios_with_window(void (^run)(void));
/* Offers reports of earlier runs; in shandalar_ios_main. */
void shandalar_ios_offer_reports(void);
