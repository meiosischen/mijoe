/* Real AppKit/PTY cells: literal overlays, viewport bounds and buffer lifetime. */
#import "MJEditorView.h"
static NSMutableArray *checks;
static BOOL waitFor(BOOL (^p)(void)) {
    NSDate *end=[NSDate dateWithTimeIntervalSinceNow:12];
    while(!p() && end.timeIntervalSinceNow>0)[NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:.02]];
    return p();
}
static void check(BOOL ok,NSString *label) {
    if(!ok){fprintf(stderr,"FAIL %s\n",label.UTF8String);exit(1);}
    [checks addObject:label];printf("PASS %s\n",label.UTF8String);fflush(stdout);
}
static NSDictionary *request(MJEditorSession *s,int action,NSString *path) {
    __block NSDictionary *r=nil;[s request:action path:path completion:^(NSDictionary *v){r=v;}];
    check(waitFor(^BOOL{return r!=nil;}),@"native control request responds");return r;
}
static int rgb(VTermColor c,MJEditorSession *s) {
    vterm_screen_convert_color_to_rgb(s.screen,&c);return c.rgb.red<<16|c.rgb.green<<8|c.rgb.blue;
}
static int palette(MJEditorSession *s,int n) {
    VTermColor c;vterm_state_get_palette_color(vterm_obtain_state(s.terminal),n,&c);return rgb(c,s);
}
static int colored(MJEditorSession *s,NSString *text,int fg,int bg) {
    int rows,cols,count=0;vterm_get_size(s.terminal,&rows,&cols);
    for(int y=1;y<rows-1;++y)for(int x=0;x+(int)text.length<=cols;++x){
        BOOL found=YES;
        for(NSUInteger n=0;n<text.length;++n){
            VTermScreenCell c;vterm_screen_get_cell(s.screen,(VTermPos){y,x+(int)n},&c);
            if(c.chars[0]!=[text characterAtIndex:n] || rgb(c.fg,s)!=fg || rgb(c.bg,s)!=bg){found=NO;break;}
        }
        if(found)++count;
    }
    return count;
}
int main(int argc,const char **argv) {
 @autoreleasepool {
  if(argc!=4)return 2;[NSApplication sharedApplication];checks=[NSMutableArray array];
  NSString *dir=[@(argv[2]) stringByAppendingPathComponent:@"目录 with spaces"];
  [NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:NULL];
  NSString *path=[dir stringByAppendingPathComponent:@"file.rs"];
  [@"fn main() {}\n" writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:NULL];
  MJEditorSession *s=[[MJEditorSession alloc]initWithExecutable:@(argv[1]) file:dir error:NULL];
  MJEditorView *view=[[MJEditorView alloc]initWithFrame:NSMakeRect(0,0,900,500)];view.session=s;
  NSDictionary *state=request(s,MIJOE_GUI_STATUS,nil);
  check([state[@"contextKind"] intValue]==2 && [state[@"contextCount"] intValue]==1,@"directory argument opens shared file picker at startup");
  [s sendText:@"\r"];state=request(s,MIJOE_GUI_STATUS,nil);
  check([state[@"file"] isEqual:path],@"Enter opens selected file from directory");
  check(![state[@"changed"] boolValue],@"directory selection leaves file clean");
  request(s,MIJOE_GUI_DISCARD,nil);check(waitFor(^BOOL{return !s.running;}),@"owned session exits");
  [[NSJSONSerialization dataWithJSONObject:checks options:NSJSONWritingPrettyPrinted error:NULL] writeToFile:@(argv[3]) atomically:YES];
 }
 return 0;
}
