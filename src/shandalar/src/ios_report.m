/* Problem reports on iOS; CrashReports.java and GitHub.java on Android, and
 * src/android/REPORTS.md says the same for both. game_report.c writes the
 * reports; this shows them to the player and files them as GitHub issues in
 * the player's name, once the player has signed in to GitHub in the browser. */
#import <CommonCrypto/CommonDigest.h>
#import <Security/Security.h>
#import <UIKit/UIKit.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <pthread.h>
#include <sys/utsname.h>
#include <time.h>

#include "game_report.h"
#include "ios_ui.h"

static NSString *const ID = @"Problem ID: ";
/* Nothing drawn for this long, and no dialog waiting: frozen. */
static const int64_t FROZEN_AFTER_MS = 20000;
static const NSUInteger MAX_BYTES = 64 * 1024;
static const NSUInteger MAX_URL = 7000;

/* ---- Files and settings ---------------------------------------------------- */

static NSString *folder(void)
{
  const char *path = getenv("SHANDALAR_REPORT_DIR");
  return path ? @(path) : NSTemporaryDirectory();
}

static NSString *report_file(NSString *kind)
{
  return [folder() stringByAppendingPathComponent:[kind stringByAppendingString:@".txt"]];
}

static NSString *setting(NSString *name)
{
  NSString *value = [NSBundle.mainBundle objectForInfoDictionaryKey:name];
  return [value isKindOfClass:NSString.class] ? value : @"";
}

static NSString *repository(void)
{
  return setting(@"ShandalarReportRepository");
}

static NSString *client(void)
{
  return setting(@"ShandalarReportClientID");
}

static NSString *site(void)
{
  NSString *test = setting(@"ShandalarReportTestServer");
  return test.length ? test : @"https://github.com";
}

static NSString *api(void)
{
  NSString *test = setting(@"ShandalarReportTestServer");
  return test.length ? test : @"https://api.github.com";
}

static NSString *read_text(NSString *path)
{
  NSData *data = [NSData dataWithContentsOfFile:path];
  if (data.length > MAX_BYTES)
    data = [data subdataWithRange:NSMakeRange(0, MAX_BYTES)];
  return data ? [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] ?: @"" : @"";
}

/* The GitHub sign-in, in the keychain; also kept in memory until the game
 * closes, for a host whose keychain does not take it. */
static NSMutableDictionary *g_remembered;

static NSDictionary *keychain_query(NSString *name)
{
  return @{(__bridge id)kSecClass : (__bridge id)kSecClassGenericPassword,
           (__bridge id)kSecAttrService : @"shandalar.github",
           (__bridge id)kSecAttrAccount : name};
}

static NSString *load(NSString *name)
{
  if (g_remembered[name])
    return g_remembered[name];
  NSMutableDictionary *query = [keychain_query(name) mutableCopy];
  query[(__bridge id)kSecReturnData] = @YES;
  CFTypeRef found = NULL;
  if (SecItemCopyMatching((__bridge CFDictionaryRef)query, &found) != errSecSuccess)
    return @"";
  NSData *data = CFBridgingRelease(found);
  return [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] ?: @"";
}

static void save(NSString *name, NSString *value)
{
  if (!g_remembered)
    g_remembered = [NSMutableDictionary dictionary];
  g_remembered[name] = value ?: @"";
  SecItemDelete((__bridge CFDictionaryRef)keychain_query(name));
  if (value.length == 0)
    return;
  NSMutableDictionary *item = [keychain_query(name) mutableCopy];
  item[(__bridge id)kSecValueData] = [value dataUsingEncoding:NSUTF8StringEncoding];
  item[(__bridge id)kSecAttrAccessible] = (__bridge id)kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly;
  SecItemAdd((__bridge CFDictionaryRef)item, NULL);
}

static BOOL always(void)
{
  return [NSUserDefaults.standardUserDefaults boolForKey:@"reportsWithoutAsking"];
}

static NSString *login(void)
{
  return repository().length && load(@"token").length ? load(@"login") : nil;
}

static void sign_out(void)
{
  save(@"token", @"");
  save(@"refresh", @"");
  save(@"login", @"");
}

/* ---- Function names --------------------------------------------------------- */

static NSString *executable_name(void)
{
  return NSBundle.mainBundle.executablePath.lastPathComponent;
}

/* The function at each offset from the executable's start, from its symbol
 * table; build-ios.sh leaves the names of functions in. */
static NSArray *function_names(NSArray<NSNumber *> *offsets)
{
  NSMutableArray *names = [NSMutableArray array];
  for (NSUInteger i = 0; i < offsets.count; ++i)
    [names addObject:NSNull.null];
  NSData *file = [NSData dataWithContentsOfFile:NSBundle.mainBundle.executablePath
                                        options:NSDataReadingMappedIfSafe
                                          error:nil];
  const uint8_t *bytes = file.bytes;
  size_t start = 0;
  if (file.length < sizeof(struct mach_header_64))
    return names;
  if (OSSwapBigToHostInt32(*(const uint32_t *)bytes) == FAT_MAGIC) {
    const struct fat_header *fat = (const struct fat_header *)bytes;
    const struct fat_arch *arch = (const struct fat_arch *)(fat + 1);
    for (uint32_t i = 0; i < OSSwapBigToHostInt32(fat->nfat_arch); ++i)
      if ((cpu_type_t)OSSwapBigToHostInt32(arch[i].cputype) == CPU_TYPE_ARM64)
        start = OSSwapBigToHostInt32(arch[i].offset);
  }
  const struct mach_header_64 *header = (const struct mach_header_64 *)(bytes + start);
  if (start + sizeof(*header) > file.length || header->magic != MH_MAGIC_64)
    return names;
  const struct load_command *command = (const struct load_command *)(header + 1);
  const struct symtab_command *table = NULL;
  uint64_t text = 0;
  for (uint32_t i = 0; i < header->ncmds; ++i) {
    if ((const uint8_t *)command + sizeof(*command) > bytes + file.length)
      return names;
    if (command->cmd == LC_SYMTAB)
      table = (const struct symtab_command *)command;
    if (command->cmd == LC_SEGMENT_64 &&
        strcmp(((const struct segment_command_64 *)command)->segname, "__TEXT") == 0)
      text = ((const struct segment_command_64 *)command)->vmaddr;
    command = (const struct load_command *)((const uint8_t *)command + command->cmdsize);
  }
  if (!table || start + table->symoff + (size_t)table->nsyms * sizeof(struct nlist_64) > file.length ||
      start + table->stroff + table->strsize > file.length)
    return names;
  const struct nlist_64 *symbols = (const struct nlist_64 *)(bytes + start + table->symoff);
  const char *strings = (const char *)(bytes + start + table->stroff);
  uint64_t best[offsets.count];
  memset(best, 0, sizeof(best));
  for (uint32_t i = 0; i < table->nsyms; ++i) {
    const struct nlist_64 *symbol = &symbols[i];
    if ((symbol->n_type & N_STAB) || (symbol->n_type & N_TYPE) != N_SECT || symbol->n_value < text ||
        symbol->n_un.n_strx >= table->strsize)
      continue;
    uint64_t at = symbol->n_value - text;
    for (NSUInteger j = 0; j < offsets.count; ++j)
      if (at <= offsets[j].unsignedLongLongValue && at >= best[j] && at > 0) {
        best[j] = at;
        const char *name = strings + symbol->n_un.n_strx;
        names[j] = @(name[0] == '_' ? name + 1 : name);
      }
  }
  return names;
}

/* ---- What is in a report --------------------------------------------------- */

static NSString *line_of(NSString *text, NSString *name)
{
  NSString *start = [name stringByAppendingString:@": "];
  for (NSString *line in [text componentsSeparatedByString:@"\n"])
    if ([line hasPrefix:start])
      return [line substringFromIndex:start.length];
  return @"";
}

static NSString *kind_of(NSString *path)
{
  NSString *name = path.lastPathComponent;
  return [name hasPrefix:@"crash"] ? @"crash" : [name hasPrefix:@"freeze"] ? @"freeze" : @"player";
}

static NSString *with_names(NSString *details)
{
  NSMutableArray<NSString *> *lines = [[details componentsSeparatedByString:@"\n"] mutableCopy];
  NSString *prefix = [executable_name() stringByAppendingString:@"+0x"];
  NSMutableArray<NSNumber *> *places = [NSMutableArray array];
  NSMutableArray<NSNumber *> *offsets = [NSMutableArray array];
  for (NSUInteger i = 0; i < lines.count; ++i)
    if ([lines[i] hasPrefix:prefix]) {
      unsigned long long offset = strtoull([lines[i] substringFromIndex:prefix.length].UTF8String, NULL, 16);
      if (i > 0 && ![lines[i - 1] isEqualToString:@"stack:"])
        --offset; /* it returns to after the call, maybe to another function */
      [places addObject:@(i)];
      [offsets addObject:@(offset)];
    }
  NSArray *names = function_names(offsets);
  for (NSUInteger i = 0; i < places.count; ++i)
    if (names[i] != NSNull.null) {
      NSUInteger at = places[i].unsignedIntegerValue;
      lines[at] = [NSString stringWithFormat:@"%@ %@", lines[at], names[i]];
    }
  return [lines componentsJoinedByString:@"\n"];
}

/* The game's functions on a report's stack, the innermost first. */
static NSArray<NSString *> *functions(NSString *details)
{
  NSMutableArray<NSString *> *names = [NSMutableArray array];
  NSRange stack = [details rangeOfString:@"stack:\n"];
  if (stack.location == NSNotFound)
    return names;
  NSString *own = [executable_name() stringByAppendingString:@"+0x"];
  for (NSString *line in [[details substringFromIndex:NSMaxRange(stack)] componentsSeparatedByString:@"\n"]) {
    if (![line containsString:@"+0x"] && ![line isEqualToString:@"?"])
      break;
    NSRange space = [line rangeOfString:@" "];
    if ([line hasPrefix:own] && space.location != NSNotFound) {
      NSString *name = [line substringFromIndex:NSMaxRange(space)];
      if (![names.lastObject isEqualToString:name]) /* the first two are often the same */
        [names addObject:name];
    }
  }
  return names;
}

/* A frozen game was looked at several times: it is stuck in what they share. */
static NSString *stuck_in(NSString *details)
{
  NSArray<NSString *> *samples = [details componentsSeparatedByString:@"sample:\n"];
  if (samples.count < 2)
    return details;
  NSArray<NSString *> *common = nil;
  for (NSString *sample in samples) {
    NSArray<NSString *> *names = functions(sample).reverseObjectEnumerator.allObjects;
    if (!common)
      common = names;
    NSUInteger same = 0;
    while (same < common.count && same < names.count && [common[same] isEqualToString:names[same]])
      ++same;
    common = [common subarrayWithRange:NSMakeRange(0, same)];
  }
  common = common.reverseObjectEnumerator.allObjects;
  if (common.count == 0)
    return samples[0];
  NSString *where = [[common subarrayWithRange:NSMakeRange(0, MIN(3, common.count))] componentsJoinedByString:@" < "];
  NSRange stack = [samples[0] rangeOfString:@"stack:\n"];
  if (stack.location == NSNotFound)
    return samples[0];
  return [samples[0] stringByReplacingCharactersInRange:stack
                                             withString:[NSString stringWithFormat:@"stuck in: %@\nstack:\n", where]];
}

/* Everything that would be sent, without the player's comment. */
static NSString *report_text(NSString *path)
{
  NSString *details = read_text(path);
  NSRange first = [details rangeOfString:@"\n"];
  if ([details hasPrefix:@"kind: "] && first.location != NSNotFound)
    details = [details substringFromIndex:NSMaxRange(first)];
  NSString *version = setting(@"ShandalarVersion");
  if (![details hasPrefix:@"version: "] || [details hasPrefix:[NSString stringWithFormat:@"version: %@\n", version]])
    details = with_names(details);
  if (![details hasPrefix:@"version: "])
    details = [NSString stringWithFormat:@"version: %@\n%@", version, details];
  struct utsname machine;
  uname(&machine);
  /* In the Simulator the machine is the Mac's; it names the phone it plays. */
  const char *simulated = getenv("SIMULATOR_MODEL_IDENTIFIER");
  if (simulated)
    snprintf(machine.machine, sizeof(machine.machine), "%s (Simulator)", simulated);
  CGSize screen = UIScreen.mainScreen.nativeBounds.size;
  return [NSString stringWithFormat:@"kind: %@\ndevice: %s\nios: %@\nscreen: %.0fx%.0f\n%@", kind_of(path),
                                    machine.machine, UIDevice.currentDevice.systemVersion,
                                    MAX(screen.width, screen.height), MIN(screen.width, screen.height),
                                    stuck_in(details)];
}

/* The last thing the game itself complained about, if that ended it. */
static NSString *complaint(NSString *text)
{
  if (![text hasPrefix:@"kind: crash"] || ![text containsString:@"\nsignal: 6\n"])
    return @"";
  NSString *last = @"";
  for (NSString *line in [text componentsSeparatedByString:@"\n"])
    if ([line hasPrefix:@"note: Assertion failed: "])
      last = [line substringFromIndex:6];
  return last;
}

/* What makes it this problem, in words that stay the same in other versions. */
static NSString *problem(NSString *text)
{
  if ([text hasPrefix:@"kind: player"])
    return @"";
  NSString *complained = complaint(text);
  if (complained.length)
    return [[NSRegularExpression regularExpressionWithPattern:@":\\d+" options:0 error:nil]
        stringByReplacingMatchesInString:complained options:0 range:NSMakeRange(0, complained.length) withTemplate:@""];
  if ([text hasPrefix:@"kind: freeze"] && line_of(text, @"stuck in").length)
    return [@"stuck in " stringByAppendingString:line_of(text, @"stuck in")];
  NSArray<NSString *> *names = functions(text);
  if (names.count)
    return [[names subarrayWithRange:NSMakeRange(0, MIN(3, names.count))] componentsJoinedByString:@" < "];
  NSString *reason = line_of(text, @"exception");
  return reason;
}

static NSString *title(NSString *text)
{
  NSString *kind = [text hasPrefix:@"kind: crash"] ? @"Crash" : [text hasPrefix:@"kind: freeze"] ? @"Freeze" : @"Problem";
  NSString *what = problem(text);
  if (what.length == 0)
    return [kind stringByAppendingString:@" report"];
  if (complaint(text).length == 0) {
    what = [what stringByReplacingOccurrencesOfString:@"stuck in " withString:@""];
    what = [@"in " stringByAppendingString:[what componentsSeparatedByString:@" < "].firstObject];
  }
  if (what.length > 90)
    what = [[what substringToIndex:89] stringByAppendingString:@"…"];
  return [NSString stringWithFormat:@"%@ %@", kind, what];
}

static NSString *problem_id(NSString *text)
{
  NSString *what = problem(text);
  if (what.length == 0)
    return @"";
  NSData *data = [[NSString stringWithFormat:@"%@ %@", line_of(text, @"kind"), what] dataUsingEncoding:NSUTF8StringEncoding];
  unsigned char hash[CC_SHA256_DIGEST_LENGTH];
  CC_SHA256(data.bytes, (CC_LONG)data.length, hash);
  NSMutableString *hex = [NSMutableString string];
  for (int i = 0; i < 6; ++i)
    [hex appendFormat:@"%02x", hash[i]];
  return hex;
}

static NSString *body(NSString *text, NSString *comment)
{
  NSString *trimmed = [comment stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
  NSString *key = problem_id(text);
  NSString *code = [text stringByReplacingOccurrencesOfString:@"```" withString:@"'''"];
  return [NSString stringWithFormat:@"%@```\n%@%@```\n%@", trimmed.length ? [trimmed stringByAppendingString:@"\n\n"] : @"",
                                    code, [code hasSuffix:@"\n"] ? @"" : @"\n",
                                    key.length ? [NSString stringWithFormat:@"\n%@%@\n", ID, key] : @""];
}

/* ---- GitHub ------------------------------------------------------------------ */

typedef NS_ENUM(NSInteger, FileResult) { FILED_NEW, FILED_COMMENT, FILED_REACTION, FILE_FAILED, FILE_SIGN_IN };

/* Waits for the network: not on the main thread. */
static NSData *http(NSString *method, NSString *address, NSDictionary *headers, NSData *body, NSInteger *status)
{
  NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:address]];
  request.HTTPMethod = method;
  request.timeoutInterval = 30;
  request.HTTPBody = body;
  [request setValue:@"shandalar" forHTTPHeaderField:@"User-Agent"];
  [headers enumerateKeysAndObjectsUsingBlock:^(NSString *name, NSString *value, BOOL *stop) {
    (void)stop;
    [request setValue:value forHTTPHeaderField:name];
  }];
  dispatch_semaphore_t done = dispatch_semaphore_create(0);
  __block NSData *answer = nil;
  __block NSInteger code = 0;
  [[NSURLSession.sharedSession dataTaskWithRequest:request
                                 completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
                                   answer = error ? nil : data;
                                   code = error ? 0 : ((NSHTTPURLResponse *)response).statusCode;
                                   dispatch_semaphore_signal(done);
                                 }] resume];
  dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
  *status = code;
  return answer;
}

static id json(NSData *data)
{
  return data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil;
}

static NSDictionary *form(NSString *path, NSDictionary *fields)
{
  NSMutableArray *pairs = [NSMutableArray array];
  NSCharacterSet *allowed = NSCharacterSet.alphanumericCharacterSet;
  [fields enumerateKeysAndObjectsUsingBlock:^(NSString *name, NSString *value, BOOL *stop) {
    (void)stop;
    [pairs addObject:[NSString stringWithFormat:@"%@=%@", name,
                                                [value stringByAddingPercentEncodingWithAllowedCharacters:allowed]]];
  }];
  NSInteger status = 0;
  NSData *answer = http(@"POST", [site() stringByAppendingString:path],
                        @{@"Accept" : @"application/json", @"Content-Type" : @"application/x-www-form-urlencoded"},
                        [[pairs componentsJoinedByString:@"&"] dataUsingEncoding:NSUTF8StringEncoding], &status);
  id result = status / 100 == 2 ? json(answer) : nil;
  return [result isKindOfClass:NSDictionary.class] ? result : nil;
}

static void keep(NSDictionary *answer)
{
  save(@"token", answer[@"access_token"]);
  save(@"refresh", [answer[@"refresh_token"] isKindOfClass:NSString.class] ? answer[@"refresh_token"] : @"");
}

static BOOL renew(void)
{
  NSString *refresh = load(@"refresh");
  if (refresh.length == 0)
    return NO;
  NSDictionary *answer = form(@"/login/oauth/access_token",
                              @{@"client_id" : client(), @"grant_type" : @"refresh_token", @"refresh_token" : refresh});
  if (![answer[@"access_token"] isKindOfClass:NSString.class])
    return NO;
  keep(answer);
  return YES;
}

/* The status of the last write GitHub turned down. */
static NSInteger g_refused;

/* Nil on failure; *signIn when the player must sign in again. */
static id request(NSString *method, NSString *path, NSDictionary *payload, BOOL *signIn)
{
  for (int attempt = 0; attempt < 2; ++attempt) {
    NSString *token = load(@"token");
    if (token.length == 0 && ![method isEqualToString:@"GET"]) {
      *signIn = YES;
      return nil;
    }
    NSMutableDictionary *headers = [@{@"Accept" : @"application/vnd.github+json", @"X-GitHub-Api-Version" : @"2022-11-28",
                                      @"Content-Type" : @"application/json"} mutableCopy];
    if (token.length)
      headers[@"Authorization"] = [@"Bearer " stringByAppendingString:token];
    NSInteger status = 0;
    NSData *answer = http(method, [api() stringByAppendingString:path], headers,
                          payload ? [NSJSONSerialization dataWithJSONObject:payload options:0 error:nil] : nil, &status);
    if (status == 401 && token.length) {
      if (attempt == 0 && renew())
        continue;
      sign_out();
      *signIn = YES;
      return nil;
    }
    if (status / 100 == 2)
      return json(answer) ?: @{};
    if (![method isEqualToString:@"GET"])
      g_refused = status;
    return nil;
  }
  return nil;
}

static NSDictionary *oldest(NSArray *issues, NSString *key, NSInteger before, NSDictionary *found)
{
  for (NSDictionary *issue in issues) {
    if (![issue isKindOfClass:NSDictionary.class] || issue[@"pull_request"])
      continue;
    NSInteger number = [issue[@"number"] integerValue];
    NSString *text = [issue[@"body"] isKindOfClass:NSString.class] ? issue[@"body"] : @"";
    if ([text containsString:[ID stringByAppendingString:key]] && (before == 0 || number < before) &&
        (!found || number < [found[@"number"] integerValue]))
      found = issue;
  }
  return found;
}

/* The oldest issue about a problem; with "before", only older ones. */
static NSDictionary *find(NSString *key, NSInteger before, BOOL *failed)
{
  BOOL signIn = NO;
  if (key.length == 0)
    return nil;
  NSString *base = [@"/repos/" stringByAppendingString:repository()];
  /* The search knows all issues, but new ones only after a while; the list knows those. */
  id list = request(@"GET", [base stringByAppendingString:@"/issues?state=all&sort=created&direction=desc&per_page=100"], nil, &signIn);
  if (![list isKindOfClass:NSArray.class]) {
    *failed = YES;
    return nil;
  }
  NSDictionary *found = oldest(list, key, before, nil);
  NSString *query = [NSString stringWithFormat:@"repo:%@ is:issue in:body \"%@\"", repository(), key];
  id search = request(@"GET", [@"/search/issues?per_page=100&q=" stringByAppendingString:
                                  [query stringByAddingPercentEncodingWithAllowedCharacters:NSCharacterSet.alphanumericCharacterSet]],
                      nil, &signIn);
  if ([search isKindOfClass:NSDictionary.class])
    found = oldest(search[@"items"], key, before, found);
  return found;
}

/* One issue for one problem: later reports add a comment if they say something
 * new, otherwise a thumbs-up. */
static FileResult file_issue(NSString *text, NSString *comment)
{
  BOOL signIn = NO;
  BOOL failed = NO;
  NSString *key = problem_id(text);
  NSString *version = line_of(text, @"version");
  NSString *full = body(text, comment);
  NSString *issues = [NSString stringWithFormat:@"/repos/%@/issues", repository()];
  NSDictionary *known = find(key, 0, &failed);
  if (failed)
    return FILE_FAILED;
  if (!known) {
    NSDictionary *mine = request(@"POST", issues, @{@"title" : title(text), @"body" : full}, &signIn);
    if (!mine)
      return signIn ? FILE_SIGN_IN : FILE_FAILED;
    NSInteger number = [mine[@"number"] integerValue];
    NSDictionary *first = find(key, number, &failed); /* someone may have been as quick */
    if (!first)
      return FILED_NEW;
    request(@"PATCH", [NSString stringWithFormat:@"%@/%ld", issues, (long)number],
            @{@"state" : @"closed", @"state_reason" : @"not_planned"}, &signIn);
    known = first;
  }
  NSString *issue = [NSString stringWithFormat:@"%@/%@", issues, known[@"number"]];
  NSString *mention = [NSString stringWithFormat:@"version: %@\n", version];
  BOOL said = [known[@"body"] isKindOfClass:NSString.class] && [known[@"body"] containsString:mention];
  if (!said) {
    id comments = request(@"GET", [issue stringByAppendingString:@"/comments?per_page=100"], nil, &signIn);
    if ([comments isKindOfClass:NSArray.class]) {
      said = [comments count] >= 100;
      for (NSDictionary *one in comments)
        said = said || ([one isKindOfClass:NSDictionary.class] && [one[@"body"] isKindOfClass:NSString.class] &&
                        [one[@"body"] containsString:mention]);
    }
  }
  BOOL wrote = [comment stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet].length > 0;
  if (wrote || !said) {
    if (!request(@"POST", [issue stringByAppendingString:@"/comments"], @{@"body" : full}, &signIn))
      return signIn ? FILE_SIGN_IN : FILE_FAILED;
    return FILED_COMMENT;
  }
  if (!request(@"POST", [issue stringByAppendingString:@"/reactions"], @{@"content" : @"+1"}, &signIn))
    return signIn ? FILE_SIGN_IN : FILE_FAILED;
  return FILED_REACTION;
}

/* ---- Talking to the player ------------------------------------------------- */

static void say(NSString *title, NSString *message)
{
  __block BOOL done = NO;
  UIAlertController *alert = [UIAlertController alertControllerWithTitle:title message:message
                                                          preferredStyle:UIAlertControllerStyleAlert];
  [alert addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a) {
           (void)a;
           done = YES;
         }]];
  [shandalar_ios_top() presentViewController:alert animated:YES completion:nil];
  shandalar_ios_wait_until(^{ return done; });
}

/* Runs work off the main thread while a message says so; then its result. */
static id busy(NSString *message, id (^work)(void))
{
  __block id result = nil;
  __block BOOL done = NO;
  __block BOOL shown = NO;
  UIAlertController *alert = [UIAlertController alertControllerWithTitle:message message:nil
                                                          preferredStyle:UIAlertControllerStyleAlert];
  [shandalar_ios_top() presentViewController:alert animated:YES completion:^{ shown = YES; }];
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    id value = work();
    dispatch_async(dispatch_get_main_queue(), ^{
      result = value;
      done = YES;
    });
  });
  shandalar_ios_wait_until(^BOOL { return done && shown; });
  __block BOOL gone = NO;
  [alert dismissViewControllerAnimated:YES completion:^{ gone = YES; }];
  shandalar_ios_wait_until(^{ return gone; });
  return result;
}

/* Without a GitHub App to sign in with, the player pastes a token of their
 * own, made on GitHub. */
@interface ShandalarTokenView : UIViewController
@property(nonatomic) UITextField *field;
@property(nonatomic) BOOL done;
@property(nonatomic) BOOL signedIn;
@property(nonatomic) BOOL saving;
@property(nonatomic) UIStackView *create; /* the two "create" buttons */
@end

@implementation ShandalarTokenView
- (UIButton *)button:(NSString *)title filled:(BOOL)filled action:(SEL)action
{
  UIButtonConfiguration *look =
      filled ? [UIButtonConfiguration filledButtonConfiguration] : [UIButtonConfiguration grayButtonConfiguration];
  look.title = title;
  UIButton *button = [UIButton buttonWithConfiguration:look primaryAction:nil];
  [button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
  return button;
}

- (void)viewDidLoad
{
  [super viewDidLoad];
  self.view.backgroundColor = UIColor.systemBackgroundColor;
  self.title = @"GitHub token";
  self.navigationItem.leftBarButtonItem = [[UIBarButtonItem alloc] initWithTitle:@"Cancel" style:UIBarButtonItemStylePlain
                                                                          target:self action:@selector(cancel)];
  UILabel *explain = [UILabel new];
  explain.numberOfLines = 0;
  explain.text = [NSString stringWithFormat:
      @"To send tickets from the game, paste a GitHub token of your own. It stays on this device and is sent only "
      @"to GitHub.\n\nIf %@ is yours: a fine-grained token for only that repository, with Issues: Read and write."
      @"\n\nOtherwise: a classic token with only public_repo. It can write to all your public repositories; GitHub "
      @"has nothing narrower for someone else's.", repository()];
  self.field = [UITextField new];
  self.field.placeholder = @"Paste the token here";
  self.field.secureTextEntry = YES;
  self.field.autocorrectionType = UITextAutocorrectionTypeNo;
  self.field.autocapitalizationType = UITextAutocapitalizationTypeNone;
  self.field.borderStyle = UITextBorderStyleRoundedRect;
  self.field.clearButtonMode = UITextFieldViewModeWhileEditing;
  self.create = [[UIStackView alloc] initWithArrangedSubviews:@[
    [self button:@"Create a fine-grained token" filled:NO action:@selector(fineGrained)],
    [self button:@"Create a classic token" filled:NO action:@selector(classic)]
  ]];
  self.create.spacing = 12;
  self.create.distribution = UIStackViewDistributionFillEqually;
  /* Save beside the field: below it, a phone held sideways does not show it. */
  UIButton *keep_it = [self button:@"Save token" filled:YES action:@selector(store)];
  [keep_it setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
  [keep_it setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
  UIStackView *paste = [[UIStackView alloc] initWithArrangedSubviews:@[ self.field, keep_it ]];
  paste.spacing = 12;
  UIStackView *column = [[UIStackView alloc] initWithArrangedSubviews:@[ explain, self.create, paste ]];
  column.axis = UILayoutConstraintAxisVertical;
  column.spacing = 12;
  column.translatesAutoresizingMaskIntoConstraints = NO;
  UIScrollView *scroll = [UIScrollView new];
  scroll.translatesAutoresizingMaskIntoConstraints = NO;
  scroll.keyboardDismissMode = UIScrollViewKeyboardDismissModeOnDrag;
  [scroll addSubview:column];
  [self.view addSubview:scroll];
  UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
  [NSLayoutConstraint activateConstraints:@[
    [scroll.topAnchor constraintEqualToAnchor:safe.topAnchor],
    [scroll.bottomAnchor constraintEqualToAnchor:self.view.keyboardLayoutGuide.topAnchor],
    [scroll.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:20],
    [scroll.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-20],
    [column.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor constant:12],
    [column.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor constant:-12],
    [column.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor],
    [column.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor],
    [column.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor],
  ]];
}

- (void)viewWillLayoutSubviews
{
  [super viewWillLayoutSubviews];
  self.create.axis = self.view.bounds.size.width > 500 ? UILayoutConstraintAxisHorizontal
                                                       : UILayoutConstraintAxisVertical;
}

- (void)open:(NSString *)path
{
  [UIApplication.sharedApplication openURL:[NSURL URLWithString:[site() stringByAppendingString:path]]
                                   options:@{}
                         completionHandler:nil];
}

- (void)fineGrained
{
  [self open:@"/settings/personal-access-tokens/new"];
}

- (void)classic
{
  [self open:@"/settings/tokens/new?scopes=public_repo&description=Shandalar%20reports"];
}

- (void)finish
{
  [self.navigationController dismissViewControllerAnimated:YES completion:^{ self.done = YES; }];
}

- (void)cancel
{
  [self finish];
}

- (void)store
{
  NSString *token = [self.field.text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
  if (token.length == 0 || self.saving)
    return;
  self.saving = YES;
  [self.field resignFirstResponder];
  /* Out of the button's handler, by a timer and not the main queue: busy()
   * waits for the main queue, which cannot run while one of its blocks does. */
  [self performSelector:@selector(check:) withObject:token afterDelay:0];
}

- (void)check:(NSString *)token
{
  NSDictionary *user = busy(@"Checking the token…", ^id {
    NSInteger status = 0;
    NSData *answer = http(@"GET", [api() stringByAppendingString:@"/user"],
                          @{@"Accept" : @"application/vnd.github+json",
                            @"Authorization" : [@"Bearer " stringByAppendingString:token]},
                          nil, &status);
    return status == 200 ? json(answer) : nil;
  });
  self.saving = NO;
  if (![user isKindOfClass:NSDictionary.class] || ![user[@"login"] isKindOfClass:NSString.class]) {
    say(@"That token did not work", @"Check that it was copied whole and has not expired.");
    return;
  }
  save(@"token", token);
  save(@"refresh", @"");
  save(@"login", user[@"login"]);
  self.signedIn = YES;
  [self finish];
}
@end

static BOOL sign_in_with_token(void)
{
  ShandalarTokenView *view = [ShandalarTokenView new];
  UINavigationController *navigation = [[UINavigationController alloc] initWithRootViewController:view];
  navigation.modalPresentationStyle = UIModalPresentationFormSheet;
  navigation.modalInPresentation = YES;
  [shandalar_ios_top() presentViewController:navigation animated:YES completion:nil];
  shandalar_ios_wait_until(^{ return view.done; });
  return view.signedIn;
}

/* Signs the player in to GitHub; NO if they gave up. */
static BOOL sign_in(void)
{
  if (client().length == 0)
    return sign_in_with_token();
  NSDictionary *code = busy(@"One moment…", ^id {
    return form(@"/login/device/code", @{@"client_id" : client()});
  });
  if (![code[@"user_code"] isKindOfClass:NSString.class] || ![code[@"device_code"] isKindOfClass:NSString.class]) {
    say(@"Signing in did not work", @"Please try again later.");
    return NO;
  }
  NSString *page = [site() stringByAppendingString:@"/login/device"]; /* not one from the answer */
  __block BOOL cancelled = NO;
  __block BOOL finished = NO;
  __block BOOL signedIn = NO;
  UIAlertController *alert = [UIAlertController
      alertControllerWithTitle:@"Sign in to GitHub"
                       message:[NSString stringWithFormat:@"Enter this code on GitHub's page:\n\n%@\n\nThe button copies it "
                                                          @"and opens the page. Then come back here. The game never sees "
                                                          @"your password, and may only write tickets about this game.",
                                                          code[@"user_code"]]
                preferredStyle:UIAlertControllerStyleAlert];
  [alert addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:^(UIAlertAction *a) {
           (void)a;
           cancelled = YES;
         }]];
  __block void (^open)(UIAlertAction *) = ^(UIAlertAction *a) {
    (void)a;
    UIPasteboard.generalPasteboard.string = code[@"user_code"];
    [UIApplication.sharedApplication openURL:[NSURL URLWithString:page] options:@{} completionHandler:nil];
    /* An alert closes when a button is pressed: show it again for when they come back. */
    dispatch_async(dispatch_get_main_queue(), ^{
      if (!finished && !cancelled)
        [shandalar_ios_top() presentViewController:alert animated:NO completion:nil];
    });
  };
  [alert addAction:[UIAlertAction actionWithTitle:@"Copy code and open" style:UIAlertActionStyleDefault handler:open]];
  [shandalar_ios_top() presentViewController:alert animated:YES completion:nil];
  NSString *device = code[@"device_code"];
  __block double interval = MAX(1, [code[@"interval"] doubleValue]);
  double until = CFAbsoluteTimeGetCurrent() + MAX(60, [code[@"expires_in"] doubleValue]);
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    BOOL ok = NO;
    while (!cancelled && CFAbsoluteTimeGetCurrent() < until) {
      [NSThread sleepForTimeInterval:interval];
      NSDictionary *answer = form(@"/login/oauth/access_token",
                                  @{@"client_id" : client(), @"device_code" : device,
                                    @"grant_type" : @"urn:ietf:params:oauth:grant-type:device_code"});
      if (!answer)
        continue; /* no network for a moment, as when switching to the browser */
      if ([answer[@"access_token"] isKindOfClass:NSString.class]) {
        keep(answer);
        BOOL signIn = NO;
        NSDictionary *user = request(@"GET", @"/user", nil, &signIn);
        if ([user[@"login"] isKindOfClass:NSString.class]) {
          save(@"login", user[@"login"]);
          ok = YES;
        }
        break;
      }
      NSString *error = answer[@"error"];
      if ([error isEqual:@"slow_down"])
        interval += 5;
      else if (![error isEqual:@"authorization_pending"])
        break;
    }
    dispatch_async(dispatch_get_main_queue(), ^{
      signedIn = ok;
      finished = YES;
    });
  });
  shandalar_ios_wait_until(^BOOL { return finished || cancelled; });
  finished = YES;
  if (alert.presentingViewController) {
    __block BOOL gone = NO;
    [alert dismissViewControllerAnimated:NO completion:^{ gone = YES; }];
    shandalar_ios_wait_until(^{ return gone; });
  }
  if (!signedIn && !cancelled)
    say(@"Signing in did not work", @"Please try again later.");
  return signedIn;
}

static BOOL send_report(NSString *path, NSString *comment, BOOL quietly)
{
  NSString *text = report_text(path);
  g_refused = 0;
  for (;;) {
    NSNumber *result = quietly ? @(file_issue(text, comment)) : busy(@"Sending…", ^id { return @(file_issue(text, comment)); });
    switch (result.integerValue) {
    case FILED_NEW:
    case FILED_COMMENT:
    case FILED_REACTION:
      [NSFileManager.defaultManager removeItemAtPath:path error:nil];
      if (!quietly)
        say(result.integerValue == FILED_NEW ? @"Thank you, the report was sent." :
            @"Thank you. This problem was known already; your report was added to it.", nil);
      return YES;
    case FILE_SIGN_IN:
      if (quietly || !sign_in())
        return NO;
      continue;
    default:
      if (!quietly && (g_refused == 403 || g_refused == 404)) {
        /* Most likely a token without the permission: let them give another. */
        sign_out();
        say(@"GitHub refused the ticket", [NSString stringWithFormat:
            @"Check that the token may write issues on %@, then try again.", repository()]);
      } else if (!quietly)
        say(@"The report could not be sent now", @"The game will offer it again next time.");
      return NO;
    }
  }
}

/* Opens GitHub's new-issue page (or the known problem) in the browser; NO if
 * it could not be opened. The report stays until its window is closed. */
static BOOL open_github(NSString *path, NSString *comment)
{
  NSString *all = report_text(path);
  NSString *key = problem_id(all);
  NSString *page = busy(@"One moment…", ^id {
    BOOL failed = NO;
    NSDictionary *known = find(key, 0, &failed);
    return known ? [NSString stringWithFormat:@"%@/%@/issues/%@", site(), repository(), known[@"number"]] : nil;
  });
  NSCharacterSet *allowed = NSCharacterSet.alphanumericCharacterSet;
  for (NSString *text = all; !page || page.length > MAX_URL; text = [text substringToIndex:text.length * 9 / 10])
    page = [NSString stringWithFormat:@"%@/%@/issues/new?title=%@&body=%@", site(), repository(),
                                      [title(all) stringByAddingPercentEncodingWithAllowedCharacters:allowed],
                                      [body(text, comment) stringByAddingPercentEncodingWithAllowedCharacters:allowed]];
  __block BOOL done = NO;
  __block BOOL opened = NO;
  [UIApplication.sharedApplication openURL:[NSURL URLWithString:page]
                                   options:@{}
                         completionHandler:^(BOOL success) {
                           opened = success;
                           done = YES;
                         }];
  shandalar_ios_wait_until(^{ return done; });
  if (!opened)
    say(@"GitHub could not be opened", @"You can share the report instead.");
  return opened;
}

/* The report window: what happened, a comment, what is in it, and the choices. */
@interface ShandalarReportView : UIViewController
@property(nonatomic, copy) NSString *path;
@property(nonatomic) UITextView *comment;
@property(nonatomic) UITextView *contents;
@property(nonatomic) NSString *choice;
@property(nonatomic) BOOL done;
@property(nonatomic) UIButton *ticket;
@property(nonatomic) UIButton *browser;
@property(nonatomic) UIStackView *choices; /* the ticket and share buttons */
@property(nonatomic) BOOL shared;
/* A ticket was asked for and did not go: keep the report for next time. */
@property(nonatomic) BOOL failed;
- (void)ticketDone:(BOOL)sent;
- (void)browserDone:(BOOL)opened;
@end

@implementation ShandalarReportView
- (void)viewDidLoad
{
  [super viewDidLoad];
  NSString *kind = kind_of(self.path);
  BOOL signs = repository().length && (client().length || login());
  self.view.backgroundColor = UIColor.systemBackgroundColor;
  self.title = [kind isEqual:@"crash"] ? @"The game closed unexpectedly"
               : [kind isEqual:@"freeze"] ? @"The game stopped responding" : @"Report a problem";
  UILabel *explain = [UILabel new];
  explain.numberOfLines = 0;
  explain.text = repository().length
      ? @"This report helps to fix the problem. It says what the game was doing and what kind of device this is, "
        @"and nothing about you. You can make it a public ticket on GitHub under your GitHub name, share it "
        @"as text, or both, so please do not write anything private."
      : @"This report helps to fix the problem. It says what the game was doing and what kind of device this is, "
        @"and nothing about you. Share it with whoever gave you the game.";
  UILabel *ask = [UILabel new];
  ask.text = @"What were you doing? (optional)";
  self.comment = [UITextView new];
  self.comment.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
  self.comment.layer.borderColor = UIColor.separatorColor.CGColor;
  self.comment.layer.borderWidth = 1;
  self.comment.layer.cornerRadius = 6;
  [self.comment.heightAnchor constraintEqualToConstant:56].active = YES;
  NSMutableArray *rows = [@[ explain, ask, self.comment ] mutableCopy];
  /* Both in the window, not the top bar, where a narrow screen hid one; side
   * by side when there is room, so that neither is below the screen's edge. */
  self.choices = [UIStackView new];
  self.choices.spacing = 12;
  self.choices.distribution = UIStackViewDistributionFillEqually;
  [rows addObject:self.choices];
  if (repository().length) {
    UIButtonConfiguration *look = [UIButtonConfiguration filledButtonConfiguration];
    look.title = login() ? @"Send as a ticket" : client().length ? @"Sign in and send a ticket"
                                                                 : @"Add a GitHub token and send a ticket";
    self.ticket = [UIButton buttonWithConfiguration:look primaryAction:nil];
    [self.ticket addTarget:self action:@selector(send) forControlEvents:UIControlEventTouchUpInside];
    [self.choices addArrangedSubview:self.ticket];
  }
  UIButtonConfiguration *plain = [UIButtonConfiguration grayButtonConfiguration];
  plain.title = @"Share as text";
  plain.image = [UIImage systemImageNamed:@"square.and.arrow.up"];
  plain.imagePadding = 6;
  UIButton *share = [UIButton buttonWithConfiguration:plain primaryAction:nil];
  [share addTarget:self action:@selector(share:) forControlEvents:UIControlEventTouchUpInside];
  [self.choices addArrangedSubview:share];
  if (repository().length && !signs) {
    UIButtonConfiguration *look = [UIButtonConfiguration grayButtonConfiguration];
    look.title = @"Write the ticket in the browser instead";
    self.browser = [UIButton buttonWithConfiguration:look primaryAction:nil];
    [self.browser addTarget:self action:@selector(browse) forControlEvents:UIControlEventTouchUpInside];
    [rows addObject:self.browser];
  }
  if (signs) {
    UISwitch *always_switch = [UISwitch new];
    always_switch.on = always();
    [always_switch addTarget:self action:@selector(alwaysChanged:) forControlEvents:UIControlEventValueChanged];
    UILabel *label = [UILabel new];
    label.text = @"Send crash reports without asking from now on";
    label.numberOfLines = 0;
    UIStackView *row = [[UIStackView alloc] initWithArrangedSubviews:@[ always_switch, label ]];
    row.spacing = 12;
    row.alignment = UIStackViewAlignmentCenter;
    [rows addObject:row];
  }
  if (login()) {
    UIButton *account = [UIButton buttonWithType:UIButtonTypeSystem];
    [account setTitle:[NSString stringWithFormat:@"Signed in to GitHub as %@. Tap to sign out.", login()]
             forState:UIControlStateNormal];
    [account addTarget:self action:@selector(signOut:) forControlEvents:UIControlEventTouchUpInside];
    [rows addObject:account];
  }
  UIButton *show = [UIButton buttonWithType:UIButtonTypeSystem];
  [show setTitle:@"What is in the report" forState:UIControlStateNormal];
  [show addTarget:self action:@selector(toggle) forControlEvents:UIControlEventTouchUpInside];
  [rows addObject:show];
  self.contents = [UITextView new];
  self.contents.editable = NO;
  self.contents.scrollEnabled = NO;
  self.contents.font = [UIFont monospacedSystemFontOfSize:11 weight:UIFontWeightRegular];
  self.contents.text = report_text(self.path);
  self.contents.hidden = YES;
  [rows addObject:self.contents];
  UIStackView *column = [[UIStackView alloc] initWithArrangedSubviews:rows];
  column.axis = UILayoutConstraintAxisVertical;
  column.spacing = 12;
  column.alignment = UIStackViewAlignmentFill;
  column.translatesAutoresizingMaskIntoConstraints = NO;
  UIScrollView *scroll = [UIScrollView new];
  scroll.translatesAutoresizingMaskIntoConstraints = NO;
  [scroll addSubview:column];
  [self.view addSubview:scroll];
  UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
  [NSLayoutConstraint activateConstraints:@[
    [scroll.topAnchor constraintEqualToAnchor:safe.topAnchor],
    [scroll.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor],
    [scroll.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:20],
    [scroll.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-20],
    [column.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor constant:12],
    [column.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor constant:-12],
    [column.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor],
    [column.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor],
    [column.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor],
  ]];
  self.navigationItem.leftBarButtonItem = [[UIBarButtonItem alloc] initWithTitle:@"Don't send" style:UIBarButtonItemStylePlain
                                                                          target:self action:@selector(skip)];
}

- (void)viewWillLayoutSubviews
{
  [super viewWillLayoutSubviews];
  self.choices.axis = self.view.bounds.size.width > 500 ? UILayoutConstraintAxisHorizontal
                                                        : UILayoutConstraintAxisVertical;
}

- (void)alwaysChanged:(UISwitch *)box
{
  [NSUserDefaults.standardUserDefaults setBool:box.on forKey:@"reportsWithoutAsking"];
}

- (void)signOut:(UIButton *)button
{
  sign_out();
  [button setTitle:@"Signed out of GitHub." forState:UIControlStateNormal];
  button.enabled = NO;
}

- (void)toggle
{
  self.contents.hidden = !self.contents.hidden;
}

- (void)finish:(NSString *)choice
{
  self.choice = choice;
  [self.navigationController dismissViewControllerAnimated:YES completion:^{ self.done = YES; }];
}

- (void)skip
{
  [self finish:@"skip"];
}

- (void)send
{
  /* The window stays, so the report can also be shared. */
  self.choice = @"ticket";
  self.done = YES;
}

- (void)browse
{
  self.choice = @"browser";
  self.done = YES;
}

- (void)used
{
  self.navigationItem.leftBarButtonItem.title = @"Done";
}

- (void)ticketDone:(BOOL)sent
{
  self.failed = !sent;
  if (!sent)
    return;
  [self used];
  UIButtonConfiguration *look = self.ticket.configuration;
  look.title = @"Ticket sent";
  self.ticket.configuration = look;
  self.ticket.enabled = NO;
  self.browser.hidden = YES; /* the report has gone */
}

- (void)browserDone:(BOOL)opened
{
  if (!opened)
    return;
  self.failed = NO;
  [self used];
}

- (void)share:(UIButton *)button
{
  /* As read when the window opened: a sent ticket removes the file. */
  NSString *text = self.contents.text;
  UIActivityViewController *sheet =
      [[UIActivityViewController alloc] initWithActivityItems:@[ body(text, self.comment.text) ] applicationActivities:nil];
  sheet.popoverPresentationController.sourceView = button;
  sheet.popoverPresentationController.sourceRect = button.bounds;
  sheet.completionWithItemsHandler = ^(UIActivityType type, BOOL completed, NSArray *items, NSError *error) {
    (void)type;
    (void)items;
    (void)error;
    if (completed) {
      self.shared = YES;
      [self used];
    }
  };
  [self presentViewController:sheet animated:YES completion:nil];
}
@end

/* Shows a report; deletes it unless sending failed. */
static void ask(NSString *path)
{
  ShandalarReportView *view = [ShandalarReportView new];
  view.path = path;
  UINavigationController *navigation = [[UINavigationController alloc] initWithRootViewController:view];
  navigation.modalPresentationStyle = UIModalPresentationFormSheet;
  navigation.modalInPresentation = YES;
  [shandalar_ios_top() presentViewController:navigation animated:YES completion:nil];
  for (;;) {
    view.done = NO;
    shandalar_ios_wait_until(^{ return view.done; });
    NSString *comment = view.comment.text ?: @"";
    if ([view.choice isEqual:@"ticket"])
      [view ticketDone:send_report(path, comment, NO)];
    else if ([view.choice isEqual:@"browser"])
      [view browserDone:open_github(path, comment)];
    else
      break;
  }
  if (!view.failed || view.shared)
    [NSFileManager.defaultManager removeItemAtPath:path error:nil];
}

void shandalar_ios_offer_reports(void)
{
  NSMutableArray<NSString *> *found = [NSMutableArray array];
  for (NSString *kind in @[ @"crash", @"freeze" ])
    if ([NSFileManager.defaultManager fileExistsAtPath:report_file(kind)])
      [found addObject:report_file(kind)];
  if (found.count == 0)
    return;
  shandalar_ios_with_window(^{
    for (NSString *path in found) {
      if (always() && login())
        busy(@"Sending a problem report…", ^id { return @(send_report(path, @"", YES)); });
      else
        ask(path);
    }
  });
}

/* ---- Called by the game ------------------------------------------------------ */

void shandalar_report_by_player(void)
{
  NSString *path = report_file(@"player");
  shandalar_report_capture(path.fileSystemRepresentation);
  ask(path);
}

static void on_exception(NSException *exception)
{
  NSString *text = [NSString stringWithFormat:@"kind: crash\nversion: %@\nexception: %@: %@\nstack:\n%@\n",
                                              setting(@"ShandalarVersion"), exception.name, exception.reason,
                                              [exception.callStackSymbols componentsJoinedByString:@"\n"]];
  [text writeToFile:report_file(@"crash") atomically:YES encoding:NSUTF8StringEncoding error:nil];
}

static int64_t now_ms(void)
{
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

/* A frozen game cannot show anything: this thread writes the report down, and
 * the next start offers it. */
static void *watch(void *unused)
{
  int64_t checked = now_ms();
  BOOL reported = NO;
  (void)unused;
  pthread_setname_np("Watch");
  for (;;) {
    sleep(2);
    int64_t now = now_ms();
    int64_t last = shandalar_report_last_frame();
    /* iOS stops the app in the background, this thread too: start counting anew. */
    if (now - checked > 5000 || shandalar_ios_waiting > 0)
      last = now;
    checked = now;
    if (now - last < 4000) {
      reported = NO;
      [NSFileManager.defaultManager removeItemAtPath:report_file(@"freeze") error:nil]; /* only slow */
    } else if (now - last > FROZEN_AFTER_MS && !reported) {
      reported = YES;
      NSString *path = report_file(@"freeze");
      NSString *sample = [NSTemporaryDirectory() stringByAppendingPathComponent:@"sample.txt"];
      if (!shandalar_report_capture(path.fileSystemRepresentation))
        continue;
      NSMutableString *text = [[@"kind: freeze\n" stringByAppendingString:read_text(path)] mutableCopy];
      for (int i = 0; i < 6; ++i) {
        usleep((useconds_t)(70 + 40 * i) * 1000);
        if (!shandalar_report_capture(sample.fileSystemRepresentation))
          break;
        NSString *taken = read_text(sample);
        NSRange stack = [taken rangeOfString:@"stack:\n"];
        if (stack.location == NSNotFound)
          continue;
        NSMutableString *lines = [NSMutableString stringWithString:@"sample:\nstack:\n"];
        for (NSString *line in [[taken substringFromIndex:NSMaxRange(stack)] componentsSeparatedByString:@"\n"]) {
          if (![line containsString:@"+0x"] && ![line isEqualToString:@"?"])
            break;
          [lines appendFormat:@"%@\n", line];
        }
        [text appendString:lines];
      }
      [text writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:nil];
    }
  }
  return NULL;
}

void shandalar_report_watch(void)
{
  static BOOL started;
  pthread_t thread;
  if (started)
    return;
  started = YES;
  NSSetUncaughtExceptionHandler(on_exception);
  pthread_create(&thread, NULL, watch, NULL);
  pthread_detach(thread);
}
