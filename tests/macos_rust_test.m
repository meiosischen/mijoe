/* Verify file-type selection and syntax colors in real AppKit/PTY cells. */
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
static void checkCircle(NSString *editor, NSString *directory, NSString *extension) {
    NSString *path = [[directory stringByAppendingPathComponent:@"circle"] stringByAppendingPathExtension:extension];
    NSString *source = @"#feature on choice\nchoice Value { int n; }\nfn probe() { return @meta T~member_types; }\n// choice match\n\"choice\"\n";
    check([source writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:NULL], @"create syntax fixture");
    MJEditorSession *session = [[MJEditorSession alloc] initWithExecutable:editor file:path error:NULL];
    MJEditorView *view = [[MJEditorView alloc] initWithFrame:NSMakeRect(0,0,1000,500)];
    view.session = session;
    request(session, MIJOE_GUI_STATUS, nil);
    BOOL cpp = ![extension isEqualToString:@"c"];
    check(waitFor(^BOOL { return colored(session, @"// choice match", 0xd0d0d0, 0x222222) > 0; }), @"comment rendered");
    for (NSString *word in @[@"fn", @"member_types"])
        check(waitFor(^BOOL { return colored(session, word, cpp ? 0x00c7e7 : 0xefd14e, 0x222222) > 0; }),
              [NSString stringWithFormat:@"%@ color in .%@", word, extension]);
    check(colored(session, @"int", 0xffb964, 0x222222) > 0, @"shared C and C++ type color");
    if (cpp)
        check(colored(session, @"@meta", 0x00c7e7, 0x222222) > 0, @"Circle meta expression");
    check(colored(session, @"\"choice\"", 0xfaff8a, 0x222222) > 0, @"Circle word inside a string");
    request(session, MIJOE_GUI_DISCARD, nil);
    check(waitFor(^BOOL { return !session.running; }), @"syntax fixture closed");
}
int main(int argc,const char **argv) {
 @autoreleasepool {
  if(argc!=4)return 2;[NSApplication sharedApplication];checks=[NSMutableArray array];
  NSString *path=[@(argv[2]) stringByAppendingPathComponent:@"syntax.rs"];
  NSString *source=@"async fn compute(value: u128) -> bool {\n    let message = \"hello\"; // comment\n    return true;\n}\nasync fn run() { compute(42).await; }\nfn borrow(value: &dyn Send) {}\n";
  [source writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:NULL];
  MJEditorSession *s=[[MJEditorSession alloc]initWithExecutable:@(argv[1]) file:path error:NULL];
  MJEditorView *view=[[MJEditorView alloc]initWithFrame:NSMakeRect(0,0,1000,500)];view.session=s;
  request(s,MIJOE_GUI_STATUS,nil);
  for(NSString *word in @[@"async",@"await",@"dyn",@"return"])
   check(waitFor(^BOOL{return colored(s,word,0x00c7e7,0x222222)>0;}),[NSString stringWithFormat:@"Rust keyword %@ renders automatically for .rs",word]);
  check(waitFor(^BOOL{return colored(s,@"u128",0xffb964,0x222222)>0;}),@"Rust primitive type has its type color");
  check(waitFor(^BOOL{return colored(s,@"// comment",0xd0d0d0,0x222222)>0;}),@"comments use bright gray against the dark background");
  check(![request(s,MIJOE_GUI_STATUS,nil)[@"changed"] boolValue],@"syntax highlighting does not modify source");
  check([[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:NULL] isEqual:source],@"source bytes preserved");
  request(s,MIJOE_GUI_DISCARD,nil);check(waitFor(^BOOL{return !s.running;}),@"owned Rust session exits");
  for (NSString *extension in @[@"cxx", @"cpp", @"hpp", @"c"])
      checkCircle(@(argv[1]), @(argv[2]), extension);
  [[NSJSONSerialization dataWithJSONObject:checks options:NSJSONWritingPrettyPrinted error:NULL] writeToFile:@(argv[3]) atomically:YES];
 }
 return 0;
}
