/* Measure a large paste through the real AppKit editor session without
 * printing or copying the source contents into the repository. */
#import "MJEditorSession.h"

@interface MJPasteProbe : NSObject <MJEditorSessionDelegate>
@property BOOL sending, processing, hidden;
@property NSUInteger updates, timerTicks;
@property NSTimeInterval maxTimerGap;
@property CFAbsoluteTime lastTimer;
@end
@implementation MJPasteProbe
- (void)editorContentChanged:(MJEditorSession *)session {}
- (void)editor:(MJEditorSession *)session stateChanged:(NSDictionary *)state {}
- (void)editor:(MJEditorSession *)session exited:(int)status {}
- (void)editor:(MJEditorSession *)session pasteProgress:(double)progress phase:(MJPasteProgressPhase)phase {
    ++self.updates;
    if (phase==MJPasteProgressSending) self.sending=YES;
    else if (phase==MJPasteProgressProcessing) self.processing=YES;
    else if (phase==MJPasteProgressHidden) self.hidden=YES;
}
- (void)timerFired:(NSTimer *)timer {
    CFAbsoluteTime now=CFAbsoluteTimeGetCurrent();
    if (self.lastTimer) self.maxTimerGap=MAX(self.maxTimerGap,now-self.lastTimer);
    self.lastTimer=now;++self.timerTicks;
}
@end

static BOOL waitFor(NSTimeInterval seconds, BOOL (^predicate)(void)) {
    NSDate *deadline=[NSDate dateWithTimeIntervalSinceNow:seconds];
    while (!predicate() && deadline.timeIntervalSinceNow>0)
        [NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
    return predicate();
}
static NSDictionary *request(MJEditorSession *session, int operation) {
    __block NSDictionary *response=nil;
    [session request:operation path:nil completion:^(NSDictionary *value){ response=value; }];
    if (!waitFor(15,^BOOL{return response!=nil;})) return nil;
    return response;
}
static void fail(NSString *message) {
    fprintf(stderr,"FAIL: %s\n",message.UTF8String);exit(1);
}

int main(int argc,const char *argv[]) {
    @autoreleasepool {
        if (argc!=5) return 2;
        [NSApplication sharedApplication];
        NSString *backend=[NSString stringWithUTF8String:argv[1]];
        NSString *sourcePath=[NSString stringWithUTF8String:argv[2]];
        NSString *directory=[NSString stringWithUTF8String:argv[3]];
        NSString *reportPath=[NSString stringWithUTF8String:argv[4]];
        NSData *source=[NSData dataWithContentsOfFile:sourcePath];
        NSString *text=[[NSString alloc] initWithData:source encoding:NSUTF8StringEncoding];
        if (!text) fail(@"source is not valid UTF-8");
        NSUInteger lines=0;const uint8_t *bytes=source.bytes;
        for (NSUInteger n=0;n<source.length;++n) {
            if (bytes[n]=='\n') ++lines;
            else if (bytes[n]=='\r' && (n+1==source.length || bytes[n+1]!='\n')) ++lines;
        }
        if (source.length && bytes[source.length-1]!='\n' && bytes[source.length-1]!='\r') ++lines;
        NSString *destination=[directory stringByAppendingPathComponent:@"large-paste-result.log"];
        if (![@"" writeToFile:destination atomically:YES encoding:NSUTF8StringEncoding error:NULL]) fail(@"cannot create destination");
        NSError *error=nil;
        MJEditorSession *session=[[MJEditorSession alloc] initWithExecutable:backend file:destination error:&error];
        if (!session) fail(error.localizedDescription ?: @"cannot start session");
        MJPasteProbe *probe=[MJPasteProbe new];session.delegate=probe;
        [session sendText:@"i"];
        NSDictionary *initial=request(session,MIJOE_GUI_STATUS);
        if (![initial[@"mode"] isEqual:@"I"]) fail(@"could not enter Insert mode");
        NSTimer *timer=[NSTimer scheduledTimerWithTimeInterval:0.02 target:probe selector:@selector(timerFired:) userInfo:nil repeats:YES];
        NSDate *started=[NSDate date];
        [session pasteText:text];
        NSTimeInterval enqueue=-started.timeIntervalSinceNow;
        if (!waitFor(180,^BOOL{return probe.hidden;})) fail(@"large paste did not receive backend acknowledgment");
        NSTimeInterval elapsed=-started.timeIntervalSinceNow;
        [timer invalidate];
        if (!(probe.sending && probe.processing && probe.hidden)) fail(@"progress phases are incomplete");
        NSDictionary *saved=request(session,MIJOE_GUI_SAVE);
        NSData *actual=[NSData dataWithContentsOfFile:destination];
        if (![saved[@"ok"] boolValue] || ![actual isEqualToData:source]) fail(@"saved paste differs from source");
        if (![request(session,MIJOE_GUI_UNDO)[@"ok"] boolValue]) fail(@"undo failed");
        NSDictionary *afterUndo=request(session,MIJOE_GUI_SAVE);
        if (![afterUndo[@"mode"] isEqual:@"I"] || [NSData dataWithContentsOfFile:destination].length) fail(@"undo did not remove one whole paste in Insert mode");
        if (![request(session,MIJOE_GUI_QUIT)[@"ok"] boolValue] || !waitFor(5,^BOOL{return !session.running;})) fail(@"session did not exit cleanly");
        NSDictionary *report=@{
            @"bytes":@(source.length),@"lines":@(lines),@"enqueueMilliseconds":@(enqueue*1000),
            @"ackMilliseconds":@(elapsed*1000),@"progressUpdates":@(probe.updates),
            @"timerTicks":@(probe.timerTicks),@"maxTimerGapMilliseconds":@(probe.maxTimerGap*1000),
            @"contentExact":@YES,@"singleUndo":@YES,@"insertModePreserved":@YES
        };
        NSData *json=[NSJSONSerialization dataWithJSONObject:report options:NSJSONWritingPrettyPrinted error:NULL];
        if (![json writeToFile:reportPath atomically:YES]) fail(@"cannot write report");
        printf("PASS large paste bytes=%lu lines=%lu ack_ms=%.1f updates=%lu max_timer_gap_ms=%.1f\n",
               (unsigned long)source.length,(unsigned long)lines,elapsed*1000,(unsigned long)probe.updates,probe.maxTimerGap*1000);
    }
    return 0;
}
