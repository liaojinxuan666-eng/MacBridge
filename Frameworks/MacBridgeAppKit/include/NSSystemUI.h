#import <Foundation/Foundation.h>
#import "NSWindow.h"
#import "NSControl.h"

NS_ASSUME_NONNULL_BEGIN

@interface NSAlert : NSObject
@property (nonatomic, copy) NSString *messageText;
@property (nonatomic, copy) NSString *informativeText;
@property (nonatomic, assign) NSAlertStyle alertStyle;
@property (nonatomic, readonly) NSArray<NSButton *> *buttons;
- (NSButton *)addButtonWithTitle:(NSString *)title;
- (NSModalResponse)runModal;
- (void)beginSheetModalForWindow:(nullable NSWindow *)sheetWindow completionHandler:(void (^ _Nullable)(NSModalResponse returnCode))handler;
@end

@interface NSOpenPanel : NSPanel
@property (nonatomic, assign) BOOL canChooseFiles;
@property (nonatomic, assign) BOOL canChooseDirectories;
@property (nonatomic, assign) BOOL allowsMultipleSelection;
@property (nonatomic, copy, nullable) NSArray<NSString *> *allowedFileTypes;
@property (nonatomic, readonly, nullable) NSURL *URL;
@property (nonatomic, readonly) NSArray<NSURL *> *URLs;
+ (NSOpenPanel *)openPanel;
- (void)beginWithCompletionHandler:(void (^)(NSModalResponse result))handler;
@end

@interface NSSavePanel : NSPanel
@property (nonatomic, copy) NSString *nameFieldStringValue;
@property (nonatomic, readonly, nullable) NSURL *URL;
+ (NSSavePanel *)savePanel;
- (void)beginWithCompletionHandler:(void (^)(NSModalResponse result))handler;
@end

@interface NSPasteboard : NSObject
+ (NSPasteboard *)generalPasteboard;
- (NSInteger)clearContents;
- (BOOL)setString:(NSString *)string forType:(NSPasteboardType)dataType;
- (nullable NSString *)stringForType:(NSPasteboardType)dataType;
@end

@interface NSWorkspace : NSObject
+ (NSWorkspace *)sharedWorkspace;
- (BOOL)openURL:(NSURL *)url;
@end

NS_ASSUME_NONNULL_END
