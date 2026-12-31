/* Deck files in and out on iOS: the Files picker and the share sheet. */
#include "decks_share.h"

#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

@interface ShandalarDeckPicker : NSObject <UIDocumentPickerDelegate>
@end

@implementation ShandalarDeckPicker

- (void)documentPicker:(UIDocumentPickerViewController *)controller
    didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls
{
  for (NSURL *url in urls) {
    NSData *data = [NSData dataWithContentsOfURL:url];
    if (data)
      shandalar_decks_picked(url.lastPathComponent.UTF8String, data.bytes, data.length);
  }
  shandalar_decks_pick_done();
}

- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)controller
{
  shandalar_decks_pick_done();
}

@end

static UIViewController *front_controller(void)
{
  UIViewController *front = nil;
  for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
    if (![scene isKindOfClass:UIWindowScene.class])
      continue;
    for (UIWindow *window in ((UIWindowScene *)scene).windows)
      if (!front || window.isKeyWindow)
        front = window.rootViewController;
  }
  while (front.presentedViewController)
    front = front.presentedViewController;
  return front;
}

void shandalar_decks_pick_files(void)
{
  static ShandalarDeckPicker *delegate; /* the picker holds it weakly */
  if (!delegate)
    delegate = [ShandalarDeckPicker new];
  /* Deck files have no types of their own, so anything can be picked. */
  UIDocumentPickerViewController *picker =
      [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[ UTTypeItem ]
                                                                  asCopy:YES];
  picker.delegate = delegate;
  picker.allowsMultipleSelection = YES;
  [front_controller() presentViewController:picker animated:YES completion:nil];
}

void shandalar_decks_share(const char *name, const void *bytes, size_t size)
{
  NSString *path = [NSTemporaryDirectory()
      stringByAppendingPathComponent:[NSString stringWithUTF8String:name]];
  if (![[NSData dataWithBytes:bytes length:size] writeToFile:path atomically:YES])
    return;
  UIActivityViewController *sheet = [[UIActivityViewController alloc]
      initWithActivityItems:@[ [NSURL fileURLWithPath:path] ]
      applicationActivities:nil];
  UIViewController *front = front_controller();
  /* An iPad shows it as a popover, which needs a place. */
  sheet.popoverPresentationController.sourceView = front.view;
  sheet.popoverPresentationController.sourceRect =
      CGRectMake(CGRectGetMidX(front.view.bounds), CGRectGetMidY(front.view.bounds), 1, 1);
  sheet.popoverPresentationController.permittedArrowDirections = 0;
  [front presentViewController:sheet animated:YES completion:nil];
}
