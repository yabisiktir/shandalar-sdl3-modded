// The iOS SDK has no libcurl; NSURLSession fetches the card art instead.
#import <Foundation/Foundation.h>
#include <stdlib.h>
#include <string.h>

/* 1 with the file in *data (the caller frees it), 0 on any failure. Waits for
 * the download, so it is for a thread of its own. */
int shandalar_ios_download(const char *url, size_t limit, void **data, size_t *size)
{
  static NSURLSession *session;
  static dispatch_once_t once;
  dispatch_once(&once, ^{
    NSURLSessionConfiguration *setup = NSURLSessionConfiguration.ephemeralSessionConfiguration;
    setup.timeoutIntervalForResource = 20;
    session = [NSURLSession sessionWithConfiguration:setup];
  });
  @autoreleasepool {
    NSURL *address = [NSURL URLWithString:@(url)];
    if (!address)
      return 0;
    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:address];
    [request setValue:@"ShandalarSDL/1.0" forHTTPHeaderField:@"User-Agent"];
    [request setValue:@"image/jpeg" forHTTPHeaderField:@"Accept"];
    __block NSData *body = nil;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    [[session dataTaskWithRequest:request
                completionHandler:^(NSData *received, NSURLResponse *response, NSError *error) {
                  if (!error && [response isKindOfClass:NSHTTPURLResponse.class] &&
                      ((NSHTTPURLResponse *)response).statusCode == 200)
                    body = received;
                  dispatch_semaphore_signal(done);
                }] resume];
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    if (!body.length || body.length > limit || !(*data = malloc(body.length)))
      return 0;
    memcpy(*data, body.bytes, body.length);
    *size = body.length;
    return 1;
  }
}
