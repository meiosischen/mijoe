#import "MJEditorSession.h"

@interface MJEditorView : NSView <NSTextInputClient>
@property(nonatomic, strong) MJEditorSession *session;
@property(nonatomic) CGFloat fontSize;
@property(nonatomic) CGFloat lineSpacing;
@property(nonatomic, readonly) BOOL displayFrozen;
- (void)resizeEditor;
- (void)invalidateTerminalRect:(VTermRect)rect;
- (void)freezeDisplay;
- (void)unfreezeDisplay;
- (void)paste:(id)sender;
- (void)insertText:(id)value;
@end
