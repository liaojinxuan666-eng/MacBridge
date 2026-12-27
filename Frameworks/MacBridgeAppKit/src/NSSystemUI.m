#import "NSSystemUI.h"
#import "MBWindowManager.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

/* ---------- NSAlert ---------- */

@interface NSAlert ()
@property (nonatomic, strong) NSMutableArray<NSButton *> *buttonStorage;
@end

@implementation NSAlert

- (instancetype)init {
    self = [super init];
    if (self) {
        _messageText = @"Alert";
        _informativeText = @"";
        _alertStyle = NSAlertStyleInformational;
        _buttonStorage = [NSMutableArray array];
    }
    return self;
}

- (NSArray<NSButton *> *)buttons {
    return [self.buttonStorage copy];
}

- (NSButton *)addButtonWithTitle:(NSString *)title {
    NSButton *btn = [NSButton buttonWithTitle:title target:nil action:nil];
    [self.buttonStorage addObject:btn];
    return btn;
}

- (void)beginSheetModalForWindow:(nullable NSWindow *)sheetWindow completionHandler:(void (^ _Nullable)(NSModalResponse returnCode))handler {
    (void)sheetWindow;
    UIViewController *presenter = [MBWindowManager sharedManager].presentingViewController;
    if (!presenter) {
        if (handler) handler(NSAlertFirstButtonReturn);
        return;
    }

    UIAlertController *ac = [UIAlertController alertControllerWithTitle:self.messageText
                                                                message:self.informativeText
                                                         preferredStyle:UIAlertControllerStyleAlert];
    if (self.buttonStorage.count == 0) {
        [ac addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:^(UIAlertAction * _Nonnull action) {
            (void)action;
            if (handler) handler(NSAlertFirstButtonReturn);
        }]];
    } else {
        for (NSUInteger i = 0; i < self.buttonStorage.count; ++i) {
            NSString *title = self.buttonStorage[i].title;
            UIAlertActionStyle st = (i == 0) ? UIAlertActionStyleDefault : UIAlertActionStyleCancel;
            NSModalResponse code = NSAlertFirstButtonReturn + (NSInteger)i;
            [ac addAction:[UIAlertAction actionWithTitle:title style:st handler:^(UIAlertAction * _Nonnull action) {
                (void)action;
                if (handler) handler(code);
            }]];
        }
    }

    dispatch_async(dispatch_get_main_queue(), ^{
        [presenter presentViewController:ac animated:YES completion:nil];
    });
}

- (NSModalResponse)runModal {
    __block BOOL done = NO;
    __block NSModalResponse result = NSAlertFirstButtonReturn;
    [self beginSheetModalForWindow:nil completionHandler:^(NSModalResponse returnCode) {
        result = returnCode;
        done = YES;
    }];
    while (!done) {
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    }
    return result;
}

@end

/* ---------- NSOpenPanel ---------- */

@interface NSOpenPanel () <UIDocumentPickerDelegate>
@property (nonatomic, copy, readwrite) NSArray<NSURL *> *URLs;
@property (nonatomic, copy, nullable) void (^completionBlock)(NSModalResponse);
@end

@implementation NSOpenPanel

+ (NSOpenPanel *)openPanel {
    NSOpenPanel *panel = [[NSOpenPanel alloc] initWithContentRect:NSMakeRect(0, 0, 400, 300)
                                                        styleMask:NSWindowStyleMaskTitled
                                                          backing:NSBackingStoreBuffered
                                                            defer:YES];
    panel.canChooseFiles = YES;
    panel.URLs = @[];
    return panel;
}

- (nullable NSURL *)URL {
    return self.URLs.firstObject;
}

- (void)beginWithCompletionHandler:(void (^)(NSModalResponse result))handler {
    UIViewController *presenter = [MBWindowManager sharedManager].presentingViewController;
    if (!presenter) {
        if (handler) handler(NSModalResponseCancel);
        return;
    }
    self.completionBlock = handler;
    NSArray<UTType *> *types = self.canChooseDirectories && !self.canChooseFiles
        ? @[ UTTypeFolder ]
        : @[ UTTypeItem ];
    UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:types asCopy:NO];
    picker.allowsMultipleSelection = self.allowsMultipleSelection;
    picker.delegate = self;
    dispatch_async(dispatch_get_main_queue(), ^{
        [presenter presentViewController:picker animated:YES completion:nil];
    });
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    (void)controller;
    self.URLs = urls ?: @[];
    void (^cb)(NSModalResponse) = self.completionBlock;
    self.completionBlock = nil;
    if (cb) cb(NSModalResponseOK);
}

- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)controller {
    (void)controller;
    void (^cb)(NSModalResponse) = self.completionBlock;
    self.completionBlock = nil;
    if (cb) cb(NSModalResponseCancel);
}

@end

/* ---------- NSSavePanel ---------- */

@interface NSSavePanel ()
@property (nonatomic, strong, readwrite, nullable) NSURL *URL;
@end

@implementation NSSavePanel

+ (NSSavePanel *)savePanel {
    NSSavePanel *panel = [[NSSavePanel alloc] initWithContentRect:NSMakeRect(0, 0, 400, 200)
                                                        styleMask:NSWindowStyleMaskTitled
                                                          backing:NSBackingStoreBuffered
                                                            defer:YES];
    panel.nameFieldStringValue = @"Untitled.txt";
    return panel;
}

- (void)beginWithCompletionHandler:(void (^)(NSModalResponse result))handler {
    UIViewController *presenter = [MBWindowManager sharedManager].presentingViewController;
    if (!presenter) {
        if (handler) handler(NSModalResponseCancel);
        return;
    }
    UIAlertController *ac = [UIAlertController alertControllerWithTitle:@"Save File to Virtual MacRoot"
                                                                message:@"Enter filename (saved to ~/Documents)"
                                                         preferredStyle:UIAlertControllerStyleAlert];
    [ac addTextFieldWithConfigurationHandler:^(UITextField * _Nonnull textField) {
        textField.text = self.nameFieldStringValue ?: @"Untitled.txt";
    }];
    [ac addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:^(UIAlertAction * _Nonnull action) {
        (void)action;
        if (handler) handler(NSModalResponseCancel);
    }]];
    [ac addAction:[UIAlertAction actionWithTitle:@"Save" style:UIAlertActionStyleDefault handler:^(UIAlertAction * _Nonnull action) {
        (void)action;
        NSString *name = ac.textFields.firstObject.text ?: @"Untitled.txt";
        NSString *docs = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject ?: NSTemporaryDirectory();
        NSString *path = [[docs stringByAppendingPathComponent:@"MacRoot/Users/mobile/Documents"] stringByAppendingPathComponent:name];
        self.URL = [NSURL fileURLWithPath:path];
        if (handler) handler(NSModalResponseOK);
    }]];
    dispatch_async(dispatch_get_main_queue(), ^{
        [presenter presentViewController:ac animated:YES completion:nil];
    });
}

@end

/* ---------- NSPasteboard ---------- */

@implementation NSPasteboard

+ (NSPasteboard *)generalPasteboard {
    static NSPasteboard *pb = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        pb = [[NSPasteboard alloc] init];
    });
    return pb;
}

- (NSInteger)clearContents {
    [UIPasteboard generalPasteboard].items = @[];
    return [UIPasteboard generalPasteboard].changeCount;
}

- (BOOL)setString:(NSString *)string forType:(NSPasteboardType)dataType {
    (void)dataType;
    [UIPasteboard generalPasteboard].string = string;
    return YES;
}

- (nullable NSString *)stringForType:(NSPasteboardType)dataType {
    (void)dataType;
    return [UIPasteboard generalPasteboard].string;
}

@end

/* ---------- NSWorkspace ---------- */

@implementation NSWorkspace

+ (NSWorkspace *)sharedWorkspace {
    static NSWorkspace *ws = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        ws = [[NSWorkspace alloc] init];
    });
    return ws;
}

- (BOOL)openURL:(NSURL *)url {
    if (!url) return NO;
    dispatch_async(dispatch_get_main_queue(), ^{
        [[UIApplication sharedApplication] openURL:url options:@{} completionHandler:nil];
    });
    return YES;
}

@end
