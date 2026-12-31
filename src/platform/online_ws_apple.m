// online_ws.h on iOS and macOS, with NSURLSession's WebSocket.
#import <Foundation/Foundation.h>
#include <string.h>

#include "platform/online_ws.h"

#define LARGEST_MESSAGE (1024 * 1024)

@interface ShandalarRelaySocket : NSObject
@property(strong) NSURLSessionWebSocketTask *task;
@property(strong) NSMutableArray<NSURLSessionWebSocketMessage *> *inbox;
@property(strong) dispatch_group_t sending;
@property(strong) dispatch_source_t pings;
@property BOOL closed;
@property BOOL awaitingPong;
@end

@implementation ShandalarRelaySocket
// Asks for the next message, again after each one, until the connection ends.
- (void)listen
{
  [self.task receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage *message, NSError *error) {
    @synchronized(self) {
      if (error != nil)
      {
        self.closed = YES;
        return;
      }
      [self.inbox addObject:message];
    }
    [self listen];
  }];
}
@end

static ShandalarRelaySocket *s_socket;

int online_ws_open(const char *url)
{
  online_ws_close();
  @autoreleasepool {
    NSURL *address = [NSURL URLWithString:@(url)];
    if (address == nil)
      return 0;
    ShandalarRelaySocket *socket = [ShandalarRelaySocket new];
    NSURLSession *session =
        [NSURLSession sessionWithConfiguration:NSURLSessionConfiguration.ephemeralSessionConfiguration];
    socket.task = [session webSocketTaskWithURL:address];
    socket.task.maximumMessageSize = LARGEST_MESSAGE;
    socket.inbox = [NSMutableArray new];
    socket.sending = dispatch_group_create();
    [socket.task resume];
    [session finishTasksAndInvalidate];
    [socket listen];

    // Keeps phone networks from dropping a quiet connection.
    __weak ShandalarRelaySocket *weak = socket;
    socket.pings = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_global_queue(0, 0));
    dispatch_source_set_timer(socket.pings, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC), 10 * NSEC_PER_SEC,
                              NSEC_PER_SEC);
    dispatch_source_set_event_handler(socket.pings, ^{
      ShandalarRelaySocket *current = weak;
      if (current == nil)
        return;
      // A connection that died while the app was away can stay silent for long:
      // one unanswered ping is enough to give up on it.
      @synchronized(current) {
        if (current.awaitingPong)
        {
          current.closed = YES;
          return;
        }
        current.awaitingPong = YES;
      }
      [current.task sendPingWithPongReceiveHandler:^(NSError *error) {
        ShandalarRelaySocket *answered = weak;
        if (answered == nil)
          return;
        @synchronized(answered) {
          answered.awaitingPong = NO;
          if (error != nil)
            answered.closed = YES;
        }
      }];
    });
    dispatch_resume(socket.pings);
    s_socket = socket;
  }
  return 1;
}

int online_ws_send(uint8_t type, const void *data, uint32_t size)
{
  ShandalarRelaySocket *socket = s_socket;
  if (socket == nil)
    return 0;
  @synchronized(socket) {
    if (socket.closed)
      return 0;
  }
  @autoreleasepool {
    NSMutableData *body = [NSMutableData dataWithCapacity:size + 1];
    [body appendBytes:&type length:1];
    if (size != 0)
      [body appendBytes:data length:size];
    dispatch_group_enter(socket.sending);
    [socket.task sendMessage:[[NSURLSessionWebSocketMessage alloc] initWithData:body]
           completionHandler:^(NSError *error) {
             if (error != nil)
               @synchronized(socket) {
                 socket.closed = YES;
               }
             dispatch_group_leave(socket.sending);
           }];
  }
  return 1;
}

int online_ws_take(int *is_text, uint8_t *type, void *data, uint32_t capacity, uint32_t *size)
{
  ShandalarRelaySocket *socket = s_socket;
  if (socket == nil)
    return -1;
  @autoreleasepool {
    NSURLSessionWebSocketMessage *message = nil;
    @synchronized(socket) {
      if (socket.inbox.count == 0)
        return socket.closed ? -1 : 0;
      message = socket.inbox.firstObject;
      [socket.inbox removeObjectAtIndex:0];
    }
    *is_text = message.type == NSURLSessionWebSocketMessageTypeString;
    NSData *body = *is_text ? [message.string dataUsingEncoding:NSUTF8StringEncoding] : message.data;
    NSUInteger skip = *is_text ? 0 : 1;
    if (body.length < skip || body.length - skip > capacity)
      return -1;
    if (!*is_text)
      *type = *(const uint8_t *)body.bytes;
    *size = (uint32_t)(body.length - skip);
    memcpy(data, (const uint8_t *)body.bytes + skip, *size);
  }
  return 1;
}

void online_ws_close(void)
{
  ShandalarRelaySocket *socket = s_socket;
  s_socket = nil;
  if (socket == nil)
    return;
  dispatch_source_cancel(socket.pings);
  dispatch_group_wait(socket.sending, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC));
  [socket.task cancelWithCloseCode:NSURLSessionWebSocketCloseCodeNormalClosure reason:nil];
}
