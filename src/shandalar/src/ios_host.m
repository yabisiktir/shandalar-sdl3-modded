/* iOS parts of the host: the game data, dialogs, zoom and the Escape gesture.
 * The game runs on the main thread (SDL's rule on iOS), so dialogs that wait
 * for the player run the main run loop until they are answered. */
#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <copyfile.h>

#include <SDL3/SDL.h>

#include "big_stack.h"
#include "ios_host.h"
#include "ios_ui.h"
#include "mobile_host.h"
#include "miniz.h"

/* ---- Waiting for the player ------------------------------------------------ */

volatile int shandalar_ios_waiting;

static void wait_until(BOOL (^done)(void))
{
  ++shandalar_ios_waiting;
  while (!done()) {
    @autoreleasepool {
      [[NSRunLoop mainRunLoop] runMode:NSDefaultRunLoopMode
                            beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    }
  }
  --shandalar_ios_waiting;
}

void shandalar_ios_wait_until(BOOL (^done)(void))
{
  wait_until(done);
}

static SDL_Window *g_game_window;

static UIViewController *top_controller(void)
{
  UIWindow *window = nil;
  if (g_game_window)
    window = (__bridge UIWindow *)SDL_GetPointerProperty(SDL_GetWindowProperties(g_game_window),
                                                         SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, NULL);
  if (!window)
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes)
      if ([scene isKindOfClass:UIWindowScene.class])
        for (UIWindow *candidate in ((UIWindowScene *)scene).windows)
          if (candidate.isKeyWindow)
            window = candidate;
  UIViewController *top = window.rootViewController;
  while (top.presentedViewController && !top.presentedViewController.isBeingDismissed)
    top = top.presentedViewController;
  return top;
}

UIViewController *shandalar_ios_top(void)
{
  return top_controller();
}

static UIWindow *new_window(UIViewController *root)
{
  UIWindowScene *scene = nil;
  for (UIScene *candidate in UIApplication.sharedApplication.connectedScenes)
    if ([candidate isKindOfClass:UIWindowScene.class])
      scene = (UIWindowScene *)candidate;
  UIWindow *window = scene ? [[UIWindow alloc] initWithWindowScene:scene]
                           : [[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
  window.rootViewController = root;
  [window makeKeyAndVisible];
  return window;
}

void shandalar_ios_with_window(void (^run)(void))
{
  UIViewController *blank = [UIViewController new];
  blank.view.backgroundColor = UIColor.blackColor;
  UIWindow *window = new_window(blank);
  run();
  window.hidden = YES;
}

/* ---- A list to choose from, with a search box ------------------------------ */

@interface ShandalarChooser : UITableViewController <UISearchResultsUpdating>
@property(nonatomic) NSArray<NSString *> *items;
@property(nonatomic) NSArray<NSNumber *> *shown;
@property(nonatomic) NSInteger current;
@property(nonatomic) NSInteger chosen;
@property(nonatomic) BOOL done;
@end

@implementation ShandalarChooser
- (void)viewDidLoad
{
  [super viewDidLoad];
  self.chosen = -1;
  [self.tableView registerClass:UITableViewCell.class forCellReuseIdentifier:@"item"];
  self.navigationItem.leftBarButtonItem =
      [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemCancel
                                                    target:self
                                                    action:@selector(cancel)];
  if (self.items.count > 12) {
    UISearchController *search = [[UISearchController alloc] initWithSearchResultsController:nil];
    search.searchResultsUpdater = self;
    search.obscuresBackgroundDuringPresentation = NO;
    self.navigationItem.searchController = search;
    self.navigationItem.hidesSearchBarWhenScrolling = NO;
  }
  [self filter:@""];
}

- (void)viewDidAppear:(BOOL)animated
{
  [super viewDidAppear:animated];
  NSUInteger row = [self.shown indexOfObject:@(self.current)];
  if (row != NSNotFound)
    [self.tableView scrollToRowAtIndexPath:[NSIndexPath indexPathForRow:row inSection:0]
                          atScrollPosition:UITableViewScrollPositionMiddle
                                  animated:NO];
}

- (void)filter:(NSString *)text
{
  NSString *wanted = [text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
  NSMutableArray<NSNumber *> *shown = [NSMutableArray array];
  [self.items enumerateObjectsUsingBlock:^(NSString *item, NSUInteger index, BOOL *stop) {
    (void)stop;
    if (wanted.length == 0 || [item localizedCaseInsensitiveContainsString:wanted])
      [shown addObject:@(index)];
  }];
  self.shown = shown;
  [self.tableView reloadData];
}

- (void)updateSearchResultsForSearchController:(UISearchController *)search
{
  [self filter:search.searchBar.text ?: @""];
}

- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section
{
  (void)table;
  (void)section;
  return (NSInteger)self.shown.count;
}

- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
  UITableViewCell *cell = [table dequeueReusableCellWithIdentifier:@"item" forIndexPath:path];
  NSInteger index = self.shown[(NSUInteger)path.row].integerValue;
  cell.textLabel.text = [self.items[(NSUInteger)index]
      stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
  cell.accessoryType = index == self.current ? UITableViewCellAccessoryCheckmark
                                             : UITableViewCellAccessoryNone;
  return cell;
}

- (void)tableView:(UITableView *)table didSelectRowAtIndexPath:(NSIndexPath *)path
{
  (void)table;
  self.chosen = self.shown[(NSUInteger)path.row].integerValue;
  [self finish];
}

- (void)cancel
{
  self.chosen = -1;
  [self finish];
}

- (void)finish
{
  [self.navigationController dismissViewControllerAnimated:YES completion:^{ self.done = YES; }];
}
@end

static NSInteger choose(NSString *title, NSArray<NSString *> *items, NSInteger current)
{
  ShandalarChooser *chooser = [[ShandalarChooser alloc] initWithStyle:UITableViewStylePlain];
  chooser.items = items;
  chooser.current = current;
  chooser.title = title;
  UINavigationController *navigation =
      [[UINavigationController alloc] initWithRootViewController:chooser];
  navigation.modalPresentationStyle = UIModalPresentationFormSheet;
  [top_controller() presentViewController:navigation animated:YES completion:nil];
  wait_until(^{ return chooser.done; });
  return chooser.chosen;
}

int shandalar_mobile_choose_item(const char *items, int current)
{
  /* The game's text is Windows-1252. */
  NSString *text = [[NSString alloc] initWithBytes:items
                                            length:strlen(items)
                                          encoding:NSWindowsCP1252StringEncoding];
  return (int)choose(nil, [text componentsSeparatedByString:@"\n"], current);
}

/* ---- Saved games ----------------------------------------------------------- */

bool shandalar_mobile_file_dialog(bool save, const char *folder, const char *extension,
                                  char *path, size_t path_size)
{
  NSString *directory = @(folder);
  NSString *suffix = [@"." stringByAppendingString:@(extension).lowercaseString];
  NSString *result = nil;
  if (save) {
    __block NSString *name = nil;
    __block BOOL done = NO;
    UIAlertController *alert =
        [UIAlertController alertControllerWithTitle:@"Save game"
                                            message:nil
                                     preferredStyle:UIAlertControllerStyleAlert];
    [alert addTextFieldWithConfigurationHandler:^(UITextField *field) {
      NSDateFormatter *format = [NSDateFormatter new];
      format.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
      format.dateFormat = @"yyyy-MM-dd HH.mm";
      field.text = [format stringFromDate:NSDate.date];
      field.clearButtonMode = UITextFieldViewModeAlways;
    }];
    [alert addAction:[UIAlertAction actionWithTitle:@"Cancel"
                                              style:UIAlertActionStyleCancel
                                            handler:^(UIAlertAction *action) {
                                              (void)action;
                                              done = YES;
                                            }]];
    [alert addAction:[UIAlertAction actionWithTitle:@"Save"
                                              style:UIAlertActionStyleDefault
                                            handler:^(UIAlertAction *action) {
                                              (void)action;
                                              name = alert.textFields.firstObject.text;
                                              done = YES;
                                            }]];
    [top_controller() presentViewController:alert animated:YES completion:nil];
    wait_until(^{ return done; });
    NSCharacterSet *bad = [NSCharacterSet characterSetWithCharactersInString:@"\\/:*?\"<>|"];
    name = [[[name componentsSeparatedByCharactersInSet:bad] componentsJoinedByString:@""]
        stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if (name.length == 0)
      return false;
    [NSFileManager.defaultManager createDirectoryAtPath:directory
                            withIntermediateDirectories:YES
                                             attributes:nil
                                                  error:nil];
    result = [directory stringByAppendingPathComponent:[name stringByAppendingString:suffix]];
  } else {
    NSMutableArray<NSString *> *saves = [NSMutableArray array];
    for (NSString *file in [NSFileManager.defaultManager contentsOfDirectoryAtPath:directory error:nil])
      if ([file.lowercaseString hasSuffix:suffix])
        [saves addObject:file];
    NSDictionary *dates = ({
      NSMutableDictionary *found = [NSMutableDictionary dictionary];
      for (NSString *file in saves)
        found[file] = [NSFileManager.defaultManager
                          attributesOfItemAtPath:[directory stringByAppendingPathComponent:file]
                                           error:nil].fileModificationDate ?: NSDate.distantPast;
      found;
    });
    [saves sortUsingComparator:^NSComparisonResult(NSString *a, NSString *b) {
      return [dates[b] compare:dates[a]];
    }];
    if (saves.count == 0) {
      __block BOOL done = NO;
      UIAlertController *alert =
          [UIAlertController alertControllerWithTitle:@"Load saved game"
                                              message:@"There are no saved games of this kind yet."
                                       preferredStyle:UIAlertControllerStyleAlert];
      [alert addAction:[UIAlertAction actionWithTitle:@"OK"
                                                style:UIAlertActionStyleDefault
                                              handler:^(UIAlertAction *action) {
                                                (void)action;
                                                done = YES;
                                              }]];
      [top_controller() presentViewController:alert animated:YES completion:nil];
      wait_until(^{ return done; });
      return false;
    }
    NSDateFormatter *format = [NSDateFormatter new];
    format.dateStyle = NSDateFormatterMediumStyle;
    format.timeStyle = NSDateFormatterShortStyle;
    NSMutableArray<NSString *> *labels = [NSMutableArray array];
    for (NSString *file in saves)
      [labels addObject:[NSString stringWithFormat:@"%@  (%@)",
                                                   [file substringToIndex:file.length - suffix.length],
                                                   [format stringFromDate:dates[file]]]];
    NSInteger chosen = choose(@"Load saved game", labels, -1);
    if (chosen < 0)
      return false;
    result = [directory stringByAppendingPathComponent:saves[(NSUInteger)chosen]];
  }
  return SDL_strlcpy(path, result.fileSystemRepresentation, path_size) < path_size;
}

/* ---- Messages -------------------------------------------------------------- */

static void tell(NSString *title, NSString *message)
{
  __block BOOL done = NO;
  UIAlertController *alert = [UIAlertController alertControllerWithTitle:title
                                                                 message:message
                                                          preferredStyle:UIAlertControllerStyleAlert];
  [alert addAction:[UIAlertAction actionWithTitle:@"OK"
                                            style:UIAlertActionStyleDefault
                                          handler:^(UIAlertAction *action) {
                                            (void)action;
                                            done = YES;
                                          }]];
  [top_controller() presentViewController:alert animated:YES completion:nil];
  wait_until(^{ return done; });
}

bool shandalar_mobile_start_adventure(void)
{
  tell(@"Shandalar", @"The adventure is not in the iPhone and iPad version yet.");
  return true;
}

/* ---- Landscape ------------------------------------------------------------- */

/* Some hosts ignore a request to turn the screen (LiveContainer shows the
 * game in a window of its own): then the game turns its own picture a
 * quarter turn, so that it fills the upright screen sideways. */
static BOOL g_manual_landscape;
static int g_manual_direction = 1; /* 1: the top is at the right, -1: at the left */
static void refit_game_view(void);

/* The game's view allows only landscape, but iOS turns an app that is
 * already up (LiveContainer runs the game inside its own, portrait app) only
 * when asked to: the button below asks. */
static void request_landscape(UIViewController *controller)
{
  if (@available(iOS 16.0, *)) {
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes) {
      if (![scene isKindOfClass:UIWindowScene.class])
        continue;
      UIWindowSceneGeometryPreferencesIOS *landscape = [[UIWindowSceneGeometryPreferencesIOS alloc]
          initWithInterfaceOrientations:UIInterfaceOrientationMaskLandscape];
      [(UIWindowScene *)scene requestGeometryUpdateWithPreferences:landscape
                                                     errorHandler:^(NSError *error) {
                                                       SDL_Log("landscape: %s", error.localizedDescription.UTF8String);
                                                     }];
    }
    [controller setNeedsUpdateOfSupportedInterfaceOrientations];
  } else {
    [UIDevice.currentDevice setValue:@(UIInterfaceOrientationLandscapeRight) forKey:@"orientation"];
    [UIViewController attemptRotationToDeviceOrientation];
  }
}

/* The game does not turn the screen by itself: a button does, while the
 * screen is upright (as LiveContainer starts it). It is not there in
 * landscape, to keep the game's own buttons clear. */
@interface ShandalarLandscapeButton : NSObject
@property(nonatomic, weak) UIWindow *window;
@property(nonatomic, strong) UIButton *button;
@property(nonatomic) NSInteger look; /* -1 none yet, 0 asks for landscape, 1 turns the other way */
- (void)update;
- (void)tapped;
@end

@implementation ShandalarLandscapeButton
- (void)tapped
{
  if (g_manual_landscape) {
    g_manual_direction = -g_manual_direction;
    refit_game_view();
    [self update];
    return;
  }
  /* SHANDALAR_MANUAL_ROTATE: skip the system's turn, to try the other. */
  if (!getenv("SHANDALAR_MANUAL_ROTATE"))
    request_landscape(self.window.rootViewController);
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.8 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
    UIWindow *window = self.window;
    if (window && window.bounds.size.height > window.bounds.size.width) {
      g_manual_landscape = YES; /* the host did not turn the screen */
      refit_game_view();
    }
    [self update];
  });
}

- (void)setLook:(NSInteger)look
{
  if (look == _look)
    return;
  _look = look;
  UIButtonConfiguration *config = [UIButtonConfiguration filledButtonConfiguration];
  if (look == 0) {
    config.title = @"Turn to landscape";
    config.image = [UIImage systemImageNamed:@"rotate.right"];
    config.imagePadding = 6;
  } else {
    config.image = [UIImage systemImageNamed:@"arrow.triangle.2.circlepath"];
  }
  config.cornerStyle = UIButtonConfigurationCornerStyleCapsule;
  config.baseBackgroundColor = [UIColor colorWithWhite:0 alpha:look == 0 ? 0.7 : 0.5];
  config.baseForegroundColor = UIColor.whiteColor;
  self.button.configuration = config;
  [self.button sizeToFit];
}

- (void)update
{
  UIWindow *window = self.window;
  if (!window)
    return;
  const BOOL upright = window.bounds.size.height > window.bounds.size.width;
  self.button.hidden = !upright;
  if (!upright)
    return;
  self.look = g_manual_landscape ? 1 : 0;
  if (g_manual_landscape) {
    /* The middle of the game's top edge: a small button, to turn it round. */
    self.button.center = CGPointMake(g_manual_direction > 0 ? window.bounds.size.width - 30 : 30,
                                     window.bounds.size.height / 2);
  } else {
    self.button.center = CGPointMake(window.bounds.size.width / 2,
                                     window.safeAreaInsets.top + 12 + self.button.bounds.size.height / 2);
  }
  [window bringSubviewToFront:self.button];
}
@end

static ShandalarLandscapeButton *g_landscape_button;

static void install_landscape_button(UIWindow *window)
{
  if (g_landscape_button || !window)
    return;
  g_landscape_button = [ShandalarLandscapeButton new];
  g_landscape_button.window = window;
  UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
  g_landscape_button.button = button;
  g_landscape_button.look = -1;
  g_landscape_button.look = 0;
  [button addTarget:g_landscape_button action:@selector(tapped) forControlEvents:UIControlEventTouchUpInside];
  button.hidden = YES;
  button.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleRightMargin;
  [window addSubview:button];
  [NSTimer scheduledTimerWithTimeInterval:0.5
                                  repeats:YES
                                    block:^(NSTimer *timer) {
                                      (void)timer;
                                      [g_landscape_button update];
                                    }];
}

/* ---- Zoom, and Escape ------------------------------------------------------ */

/* Two fingers zoom and move the game's view. iOS hands the game's view its
 * touches in its own coordinates, so the game needs to know nothing of this. */
@interface ShandalarZoom : NSObject <UIGestureRecognizerDelegate>
@property(nonatomic, weak) UIView *view;
@property(nonatomic) CGFloat scale;
@property(nonatomic) CGPoint offset; /* where the view's top left corner is */
@property(nonatomic, weak) UIPanGestureRecognizer *edge;
- (void)fit;
@end

@implementation ShandalarZoom
/* A new size (the screen turned): the old zoom would put the game elsewhere. */
/* The game's view fills its window. iOS does not always see to that: an app
 * started in portrait and turned (LiveContainer is portrait) keeps a portrait
 * view in a landscape window, and a zoomed view gets sized with the zoom on.
 * Either way the game showed in a corner, the rest black. */
- (void)fit
{
  static BOOL fitting;
  UIView *view = self.view;
  UIWindow *window = view.window;
  if (fitting || !window)
    return;
  if (g_manual_landscape && window.bounds.size.width > window.bounds.size.height)
    g_manual_landscape = NO; /* the system turned the screen after all */
  if (g_manual_landscape) {
    const CGSize size = window.bounds.size;
    const CGRect bounds = CGRectMake(0, 0, size.height, size.width);
    const CGPoint centre = CGPointMake(size.width / 2, size.height / 2);
    const CGAffineTransform turn = CGAffineTransformMakeRotation(g_manual_direction * M_PI_2);
    if (CGRectEqualToRect(view.bounds, bounds) && CGPointEqualToPoint(view.center, centre) &&
        CGAffineTransformEqualToTransform(view.transform, turn))
      return;
    fitting = YES;
    self.scale = 1;
    self.offset = CGPointZero;
    view.transform = CGAffineTransformIdentity;
    view.bounds = bounds;
    view.center = centre;
    view.transform = turn;
    [view setNeedsLayout];
    [view layoutIfNeeded];
    fitting = NO;
    return;
  }
  if (CGAffineTransformIsIdentity(view.transform) && CGRectEqualToRect(view.frame, window.bounds))
    return;
  if (getenv("SHANDALAR_TOUCH_LOG"))
    SDL_Log("view: %.0fx%.0f fitted to its window, %.0fx%.0f", view.bounds.size.width,
            view.bounds.size.height, window.bounds.size.width, window.bounds.size.height);
  fitting = YES;
  self.scale = 1;
  self.offset = CGPointZero;
  view.transform = CGAffineTransformIdentity;
  view.frame = window.bounds;
  [view setNeedsLayout];
  [view layoutIfNeeded];
  fitting = NO;
}

- (void)observeValueForKeyPath:(NSString *)path
                      ofObject:(id)object
                        change:(NSDictionary *)change
                       context:(void *)context
{
  (void)path;
  (void)object;
  (void)context;
  CGRect before = [change[NSKeyValueChangeOldKey] CGRectValue];
  CGRect after = [change[NSKeyValueChangeNewKey] CGRectValue];
  if (CGSizeEqualToSize(before.size, after.size))
    return;
  /* After UIKit's own layout for the new size. */
  dispatch_async(dispatch_get_main_queue(), ^{ [self fit]; });
}

- (BOOL)gestureRecognizer:(UIGestureRecognizer *)first
    shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer *)second
{
  (void)first;
  (void)second;
  return YES;
}

- (void)apply
{
  UIView *view = self.view;
  /* All in the window's coordinates, where a turned view lies on its side. */
  CGSize size = view.bounds.size;
  CGAffineTransform turn = CGAffineTransformIdentity;
  if (g_manual_landscape) {
    size = CGSizeMake(size.height, size.width);
    turn = CGAffineTransformMakeRotation(g_manual_direction * M_PI_2);
  }
  CGPoint offset = self.offset;
  offset.x = MAX(size.width * (1 - self.scale), MIN(0, offset.x));
  offset.y = MAX(size.height * (1 - self.scale), MIN(0, offset.y));
  self.offset = offset;
  /* Transforms turn about the view's centre; this keeps them at the top left. */
  view.transform = CGAffineTransformConcat(
      turn, CGAffineTransformMake(self.scale, 0, 0, self.scale,
                                  offset.x - size.width * (1 - self.scale) / 2,
                                  offset.y - size.height * (1 - self.scale) / 2));
}

- (void)pinched:(UIPinchGestureRecognizer *)pinch
{
  UIView *on = self.view.superview;
  CGPoint centre = [pinch locationInView:on];
  CGFloat old = self.scale;
  self.scale = MAX(1, MIN(4, self.scale * pinch.scale));
  pinch.scale = 1;
  /* What is between the fingers stays there. */
  self.offset = CGPointMake(centre.x - (centre.x - self.offset.x) * self.scale / old,
                            centre.y - (centre.y - self.offset.y) * self.scale / old);
  if (pinch.state == UIGestureRecognizerStateEnded && self.scale < 1.05)
    self.scale = 1;
  [self apply];
}

- (void)moved:(UIPanGestureRecognizer *)pan
{
  CGPoint by = [pan translationInView:self.view.superview];
  [pan setTranslation:CGPointZero inView:self.view.superview];
  self.offset = CGPointMake(self.offset.x + by.x, self.offset.y + by.y);
  [self apply];
}

/* Escape is a swipe in from the left edge, like Back elsewhere. iOS's own
 * edge recognizer misses it in landscape, next to the camera; this one
 * starts only for a finger that begins at the edge and moves right. */
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)recognizer
{
  if (recognizer != self.edge)
    return YES;
  UIPanGestureRecognizer *pan = (UIPanGestureRecognizer *)recognizer;
  CGPoint at = [pan locationInView:pan.view];
  CGPoint moved = [pan translationInView:pan.view];
  CGPoint speed = [pan velocityInView:pan.view];
  return at.x - moved.x < 24 && speed.x > 2 * fabs(speed.y);
}

- (void)escape:(UIPanGestureRecognizer *)edge
{
  if (edge.state != UIGestureRecognizerStateBegan)
    return;
  for (int down = 1; down >= 0; --down) {
    SDL_Event event;
    SDL_zero(event);
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.down = down;
    event.key.key = SDLK_ESCAPE;
    event.key.scancode = SDL_SCANCODE_ESCAPE;
    event.key.windowID = SDL_GetWindowID(g_game_window);
    SDL_PushEvent(&event);
  }
}
@end

static ShandalarZoom *g_zoom;

static void refit_game_view(void)
{
  [g_zoom fit];
}

void shandalar_mobile_window_ready(SDL_Window *window)
{
  UIWindow *ui = (__bridge UIWindow *)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                                             SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, NULL);
  UIView *view = ui.rootViewController.view;
  g_game_window = window;
  if (!view || g_zoom)
    return;
  g_zoom = [ShandalarZoom new];
  g_zoom.view = view;
  [view.layer addObserver:g_zoom
               forKeyPath:@"bounds"
                  options:NSKeyValueObservingOptionOld | NSKeyValueObservingOptionNew
                  context:NULL];
  [ui.layer addObserver:g_zoom
             forKeyPath:@"bounds"
                options:NSKeyValueObservingOptionOld | NSKeyValueObservingOptionNew
                context:NULL];
  dispatch_async(dispatch_get_main_queue(), ^{ [g_zoom fit]; });
  install_landscape_button(ui);
  g_zoom.scale = 1;
  ui.backgroundColor = UIColor.blackColor;
  UIPinchGestureRecognizer *pinch = [[UIPinchGestureRecognizer alloc] initWithTarget:g_zoom
                                                                              action:@selector(pinched:)];
  UIPanGestureRecognizer *pan = [[UIPanGestureRecognizer alloc] initWithTarget:g_zoom
                                                                        action:@selector(moved:)];
  pan.minimumNumberOfTouches = 2;
  pan.maximumNumberOfTouches = 2;
  pinch.delegate = pan.delegate = g_zoom;
  UIPanGestureRecognizer *edge = [[UIPanGestureRecognizer alloc] initWithTarget:g_zoom
                                                                         action:@selector(escape:)];
  edge.maximumNumberOfTouches = 1;
  edge.delegate = g_zoom;
  g_zoom.edge = edge;
  /* Fingers taken by these are cancelled for the game: no stray clicks. */
  [ui addGestureRecognizer:pinch];
  [ui addGestureRecognizer:pan];
  [ui addGestureRecognizer:edge];
}

/* ---- The game data --------------------------------------------------------- */

static NSString *support_folder(NSString *name)
{
  NSString *support = NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory,
                                                          NSUserDomainMask, YES).firstObject;
  NSString *folder = [support stringByAppendingPathComponent:name];
  [NSFileManager.defaultManager createDirectoryAtPath:folder
                          withIntermediateDirectories:YES
                                           attributes:nil
                                                error:nil];
  return folder;
}

static BOOL has_game(NSString *folder)
{
  NSFileManager *files = NSFileManager.defaultManager;
  return [files fileExistsAtPath:[folder stringByAppendingPathComponent:@"Cards.dat"]] ||
         [files fileExistsAtPath:[folder stringByAppendingPathComponent:@"cards.dat"]];
}

/* The folder with Cards.dat in it, there or one or two levels down. */
static NSString *find_game(NSString *folder, int depth)
{
  if (has_game(folder))
    return folder;
  if (depth == 0)
    return nil;
  for (NSString *name in [NSFileManager.defaultManager contentsOfDirectoryAtPath:folder error:nil]) {
    BOOL directory = NO;
    NSString *inside = [folder stringByAppendingPathComponent:name];
    if (![name hasPrefix:@"."] &&
        [NSFileManager.defaultManager fileExistsAtPath:inside isDirectory:&directory] && directory) {
      NSString *found = find_game(inside, depth - 1);
      if (found)
        return found;
    }
  }
  return nil;
}

/* What players put in the app's folder in Files or Finder comes first. */
static NSString *game_folder(void)
{
  NSString *documents = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,
                                                            NSUserDomainMask, YES).firstObject;
  NSString *found = find_game(documents, 2);
  return found ?: (has_game(support_folder(@"Game")) ? support_folder(@"Game") : nil);
}

static void keep_out_of_backups(NSString *folder)
{
  [[NSURL fileURLWithPath:folder] setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nil];
}

/* What the player made or changed in the old game folder (decks, edited
 * files) goes along into the new one: files the new one lacks, and files
 * changed since the old one was installed. */
static void keep_player_files(NSString *old, NSString *game)
{
  NSFileManager *files = NSFileManager.defaultManager;
  NSDate *installed = [files attributesOfItemAtPath:[old stringByAppendingPathComponent:@".bundle-version"]
                                              error:nil]
                          .fileModificationDate;
  NSDirectoryEnumerator *walk = [files enumeratorAtPath:old];
  NSUInteger kept = 0;
  for (NSString *path in walk) {
    if (![walk.fileAttributes.fileType isEqualToString:NSFileTypeRegular] ||
        [path.lastPathComponent isEqualToString:@".bundle-version"])
      continue;
    NSString *from = [old stringByAppendingPathComponent:path];
    NSString *to = [game stringByAppendingPathComponent:path];
    BOOL exists = [files fileExistsAtPath:to];
    if (exists) {
      /* Without the date of the old install, the new data wins. */
      if (!installed ||
          [walk.fileAttributes.fileModificationDate timeIntervalSinceDate:installed] <= 2.0)
        continue;
      [files removeItemAtPath:to error:nil];
    }
    [files createDirectoryAtPath:to.stringByDeletingLastPathComponent
        withIntermediateDirectories:YES
                         attributes:nil
                              error:nil];
    if ([files moveItemAtPath:from toPath:to error:nil])
      ++kept;
  }
  if (kept)
    NSLog(@"Magic Duel: kept %lu of the player's files from the old game data",
          (unsigned long)kept);
}

/* Moves "from" into place as the game's folder. */
static BOOL install(NSString *from)
{
  NSString *game = support_folder(@"Game");
  NSString *old = [game stringByAppendingString:@".old"];
  NSFileManager *files = NSFileManager.defaultManager;
  [files removeItemAtPath:old error:nil];
  if (![files moveItemAtPath:game toPath:old error:nil] ||
      ![files moveItemAtPath:from toPath:game error:nil])
    return NO;
  keep_player_files(old, game);
  [files removeItemAtPath:old error:nil];
  keep_out_of_backups(game);
  return YES;
}

/* The full build brings the data along. Cloned, it takes no room twice. */
static NSString *bundled_data(void)
{
  return [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:@"assets"];
}

static BOOL bundled_is_new(void)
{
  NSString *version = [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleVersion"];
  NSString *marker = [support_folder(@"Game") stringByAppendingPathComponent:@".bundle-version"];
  NSString *installed = [NSString stringWithContentsOfFile:marker encoding:NSUTF8StringEncoding error:nil];
  return has_game(bundled_data()) && ![installed isEqualToString:version];
}

/* Off the main thread: where cloning is not possible, it copies 1 GB. */
static void install_bundled(void)
{
  NSString *bundled = bundled_data();
  NSString *version = [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleVersion"];
  NSString *part = support_folder(@"Game.part");
  [NSFileManager.defaultManager removeItemAtPath:part error:nil];
  if (copyfile(bundled.fileSystemRepresentation, part.fileSystemRepresentation, NULL,
               COPYFILE_ALL | COPYFILE_RECURSIVE | COPYFILE_CLONE) == 0 &&
      [version writeToFile:[part stringByAppendingPathComponent:@".bundle-version"]
                atomically:YES
                  encoding:NSUTF8StringEncoding
                     error:nil])
    install(part);
}

/* miniz is built without its own file functions. */
static size_t zip_read(void *file, mz_uint64 at, void *buffer, size_t size)
{
  return fseeko((FILE *)file, (off_t)at, SEEK_SET) == 0 ? fread(buffer, 1, size, (FILE *)file) : 0;
}

static size_t zip_write(void *file, mz_uint64 at, const void *buffer, size_t size)
{
  (void)at; /* in order */
  return fwrite(buffer, 1, size, (FILE *)file);
}

static NSString *unzip(NSURL *zip)
{
  NSString *part = support_folder(@"Game.part");
  mz_zip_archive archive;
  mz_uint count;
  NSString *failure = nil;
  [NSFileManager.defaultManager removeItemAtPath:part error:nil];
  memset(&archive, 0, sizeof(archive));
  FILE *source = fopen(zip.fileSystemRepresentation, "rb");
  if (!source)
    return @"The zip file could not be read.";
  fseeko(source, 0, SEEK_END);
  archive.m_pRead = zip_read;
  archive.m_pIO_opaque = source;
  if (!mz_zip_reader_init(&archive, (mz_uint64)ftello(source), 0)) {
    fclose(source);
    return @"This is not a zip file.";
  }
  count = mz_zip_reader_get_num_files(&archive);
  for (mz_uint i = 0; i < count && !failure; ++i) {
    char name[1024];
    mz_zip_reader_get_filename(&archive, i, name, sizeof(name));
    NSString *relative = [NSString stringWithUTF8String:name] ?: @"";
    if ([relative hasPrefix:@"/"] || [relative containsString:@".."] || [relative containsString:@"\\"])
      continue; /* not inside the folder */
    NSString *target = [part stringByAppendingPathComponent:relative];
    if (mz_zip_reader_is_file_a_directory(&archive, i)) {
      [NSFileManager.defaultManager createDirectoryAtPath:target withIntermediateDirectories:YES attributes:nil error:nil];
      continue;
    }
    [NSFileManager.defaultManager createDirectoryAtPath:target.stringByDeletingLastPathComponent
                            withIntermediateDirectories:YES
                                             attributes:nil
                                                  error:nil];
    FILE *out = fopen(target.fileSystemRepresentation, "wb");
    bool written = out && mz_zip_reader_extract_to_callback(&archive, i, zip_write, out, 0);
    if (out && fclose(out) != 0)
      written = false;
    if (!written)
      failure = @"Unpacking failed. The device may be full.";
  }
  mz_zip_reader_end(&archive);
  fclose(source);
  if (failure)
    return failure;
  NSString *found = find_game(part, 2);
  if (!found)
    return @"There is no Cards.dat in the zip.";
  if (![found isEqualToString:part]) { /* the zip had a folder around the game */
    NSString *inner = [support_folder(@"Game.inner") stringByAppendingString:@""];
    [NSFileManager.defaultManager removeItemAtPath:inner error:nil];
    [NSFileManager.defaultManager moveItemAtPath:found toPath:inner error:nil];
    [NSFileManager.defaultManager removeItemAtPath:part error:nil];
    [NSFileManager.defaultManager moveItemAtPath:inner toPath:part error:nil];
  }
  return install(part) ? nil : @"The game data could not be put in place.";
}

static NSString *copy_folder(NSURL *folder)
{
  NSString *part = support_folder(@"Game.part");
  NSString *failure = nil;
  BOOL scoped = [folder startAccessingSecurityScopedResource];
  NSString *found = find_game(folder.path, 1);
  [NSFileManager.defaultManager removeItemAtPath:part error:nil];
  if (!found)
    failure = @"There is no Cards.dat in that folder.";
  else if (![NSFileManager.defaultManager copyItemAtPath:found toPath:part error:nil])
    failure = @"Copying failed. The device may be full.";
  if (scoped)
    [folder stopAccessingSecurityScopedResource];
  return failure ?: (install(part) ? nil : @"The game data could not be put in place.");
}

/* How many files and bytes: the same twice, and a copy has finished. */
static NSString *folder_summary(NSString *folder)
{
  unsigned long long files = 0, bytes = 0;
  NSDirectoryEnumerator *walk = [NSFileManager.defaultManager enumeratorAtPath:folder];
  for (NSString *name in walk) {
    (void)name;
    if ([walk.fileAttributes.fileType isEqualToString:NSFileTypeRegular]) {
      ++files;
      bytes += walk.fileAttributes.fileSize;
    }
  }
  return [NSString stringWithFormat:@"%llu %llu", files, bytes];
}

/* Asks for the data, until it is there. */
@interface ShandalarSetup : UIViewController <UIDocumentPickerDelegate>
@property(nonatomic) UILabel *message;
@property(nonatomic) UIActivityIndicatorView *busy;
@property(nonatomic) NSArray<UIButton *> *buttons;
@property(nonatomic) BOOL done;
@property(nonatomic) BOOL zip;
@property(nonatomic) BOOL importing;
@end

@implementation ShandalarSetup
- (void)viewDidLoad
{
  [super viewDidLoad];
  self.view.backgroundColor = UIColor.systemBackgroundColor;
  UILabel *title = [UILabel new];
  title.text = @"Magic Duel needs the game data";
  title.font = [UIFont preferredFontForTextStyle:UIFontTextStyleTitle2];
  self.message = [UILabel new];
  self.message.numberOfLines = 0;
  self.message.text =
      @"Copy your Manalink folder, the one with Cards.dat in it, into this app's folder: in the Files "
      @"app under On My iPhone > Magic Duel, or from a Mac with Finder (your device > Files > Magic "
      @"Duel). Or choose the folder, or a zip of it, here; that copy needs about 1 GB.";
  UIButton *(^button)(NSString *, SEL) = ^(NSString *text, SEL action) {
    UIButton *made = [UIButton buttonWithType:UIButtonTypeSystem];
    [made setTitle:text forState:UIControlStateNormal];
    made.titleLabel.font = [UIFont preferredFontForTextStyle:UIFontTextStyleHeadline];
    [made addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
    return made;
  };
  self.buttons = @[ button(@"Choose folder", @selector(chooseFolder)), button(@"Choose zip file", @selector(chooseZip)) ];
  self.busy = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleLarge];
  self.busy.hidesWhenStopped = YES;
  UIStackView *column = [[UIStackView alloc] initWithArrangedSubviews:@[ title, self.message, self.buttons[0], self.buttons[1], self.busy ]];
  column.axis = UILayoutConstraintAxisVertical;
  column.spacing = 20;
  column.alignment = UIStackViewAlignmentCenter;
  column.translatesAutoresizingMaskIntoConstraints = NO;
  self.message.textAlignment = NSTextAlignmentCenter;
  [self.view addSubview:column];
  UILayoutGuide *margins = self.view.readableContentGuide;
  [NSLayoutConstraint activateConstraints:@[
    [column.leadingAnchor constraintEqualToAnchor:margins.leadingAnchor],
    [column.trailingAnchor constraintEqualToAnchor:margins.trailingAnchor],
    [column.centerYAnchor constraintEqualToAnchor:self.view.centerYAnchor],
  ]];
  /* Copying in Files or Finder: notice when it is there, and finished. */
  __block NSString *last = nil;
  __block int same = 0;
  [NSTimer scheduledTimerWithTimeInterval:2
                                  repeats:YES
                                    block:^(NSTimer *timer) {
                                      if (self.importing)
                                        return; /* the app copies; it says when it is done */
                                      NSString *found = game_folder();
                                      NSString *now = found ? folder_summary(found) : nil;
                                      same = now && [now isEqualToString:last] ? same + 1 : 0;
                                      last = now;
                                      if (found && !self.busy.isAnimating) {
                                        self.message.text = @"Found the game data. Waiting for the copy to finish…";
                                        for (UIButton *button in self.buttons)
                                          button.enabled = NO;
                                        [self.busy startAnimating];
                                      }
                                      if (same >= 2) { /* nothing changed for 4 seconds */
                                        [timer invalidate];
                                        self.done = YES;
                                      }
                                    }];
}

- (void)pick:(UTType *)type
{
  UIDocumentPickerViewController *picker =
      [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[ type ] asCopy:type != UTTypeFolder];
  picker.delegate = self;
  self.zip = type != UTTypeFolder;
  [self presentViewController:picker animated:YES completion:nil];
}

- (void)chooseFolder
{
  [self pick:UTTypeFolder];
}

- (void)chooseZip
{
  [self pick:UTTypeZIP];
}

- (void)documentPicker:(UIDocumentPickerViewController *)picker didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls
{
  NSURL *chosen = urls.firstObject;
  BOOL zip = self.zip;
  (void)picker;
  for (UIButton *button in self.buttons)
    button.enabled = NO;
  self.importing = YES;
  self.message.text = @"Copying the game data. This happens once and takes a minute or two; please keep the app open.";
  [self.busy startAnimating];
  UIApplication.sharedApplication.idleTimerDisabled = YES;
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    NSString *failure = zip ? unzip(chosen) : copy_folder(chosen);
    dispatch_async(dispatch_get_main_queue(), ^{
      UIApplication.sharedApplication.idleTimerDisabled = NO;
      self.importing = NO;
      [self.busy stopAnimating];
      for (UIButton *button in self.buttons)
        button.enabled = YES;
      if (failure)
        self.message.text = [@"That did not work: " stringByAppendingString:failure];
      else
        self.done = YES;
    });
  });
}
@end

static NSString *prepare_game_folder(void)
{
  if (bundled_is_new()) {
    UIViewController *wait = [UIViewController new];
    UILabel *label = [UILabel new];
    UIActivityIndicatorView *busy =
        [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleLarge];
    label.text = @"Preparing the game data. This happens once.";
    label.textColor = UIColor.whiteColor;
    busy.color = UIColor.whiteColor;
    [busy startAnimating];
    UIStackView *column = [[UIStackView alloc] initWithArrangedSubviews:@[ busy, label ]];
    column.axis = UILayoutConstraintAxisVertical;
    column.spacing = 20;
    column.alignment = UIStackViewAlignmentCenter;
    column.translatesAutoresizingMaskIntoConstraints = NO;
    wait.view.backgroundColor = UIColor.blackColor;
    [wait.view addSubview:column];
    [NSLayoutConstraint activateConstraints:@[
      [column.centerXAnchor constraintEqualToAnchor:wait.view.centerXAnchor],
      [column.centerYAnchor constraintEqualToAnchor:wait.view.centerYAnchor],
    ]];
    UIWindow *window = new_window(wait);
    __block BOOL done = NO;
    UIApplication.sharedApplication.idleTimerDisabled = YES;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
      install_bundled();
      dispatch_async(dispatch_get_main_queue(), ^{ done = YES; });
    });
    wait_until(^{ return done; });
    UIApplication.sharedApplication.idleTimerDisabled = NO;
    window.hidden = YES;
  }
  NSString *found = game_folder();
  if (found)
    return found;
  ShandalarSetup *setup = [ShandalarSetup new];
  UIWindow *window = new_window(setup);
  wait_until(^{ return setup.done; });
  window.hidden = YES;
  return game_folder();
}

/* ---- Starting -------------------------------------------------------------- */

int shandalar_ios_main(int argc, char **argv, int (*game)(int, char **))
{
  static char *arguments[3];
  static char root[1024];
  NSString *folder;
  NSString *version = [NSBundle.mainBundle objectForInfoDictionaryKey:@"ShandalarVersion"];
  (void)argc;
  setenv("SHANDALAR_USER_DATA_DIR", support_folder(@"userdata").fileSystemRepresentation, 1);
  setenv("SHANDALAR_REPORT_DIR", support_folder(@"reports").fileSystemRepresentation, 1);
  if (version)
    setenv("SHANDALAR_VERSION", version.UTF8String, 1);
  /* A landscape game. */
  /* SHANDALAR_ORIENTATIONS: to try others, as hosts like LiveContainer may. */
  SDL_SetHint(SDL_HINT_ORIENTATIONS,
              getenv("SHANDALAR_ORIENTATIONS") ? getenv("SHANDALAR_ORIENTATIONS")
                                               : "LandscapeLeft LandscapeRight");
  shandalar_ios_offer_reports();
  folder = prepare_game_folder();
  if (!folder)
    return 1;
  SDL_strlcpy(root, folder.fileSystemRepresentation, sizeof(root));
  /* The engine builds paths from the game's folder in Windows-sized buffers,
   * some of 128 bytes, and an app's folder is a long path on iOS. The game
   * starts in its folder, so it is "." to the game. */
  if (chdir(root) != 0)
    return 1;
  arguments[0] = argv[0];
  arguments[1] = ".";
  /* Magic.exe asked Windows for 2 MB, in 32-bit frames. */
  return shandalar_run_on_big_stack(game, 2, arguments, 64u << 20);
}
