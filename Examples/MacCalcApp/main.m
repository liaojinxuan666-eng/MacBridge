#import <Cocoa/Cocoa.h>

@interface MacCalcAppDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate>
@property (nonatomic, strong) NSWindow *window;
@property (nonatomic, strong) NSTextField *displayField;
@property (nonatomic, assign) double accumulator;
@property (nonatomic, copy) NSString *pendingOp;
@property (nonatomic, assign) BOOL resetOnNextDigit;
@end

@implementation MacCalcAppDelegate

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    (void)notification;

    /* Menu bar */
    NSMenu *mainMenu = [[NSMenu alloc] initWithTitle:@"MainMenu"];
    NSMenuItem *appItem = [[NSMenuItem alloc] initWithTitle:@"MacCalc" action:nil keyEquivalent:@""];
    NSMenu *appMenu = [[NSMenu alloc] initWithTitle:@"MacCalc"];
    [appMenu addItemWithTitle:@"About MacCalc" action:@selector(showAbout:) keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:@"Quit MacCalc" action:@selector(terminate:) keyEquivalent:@"q"];
    appItem.submenu = appMenu;
    [mainMenu addItem:appItem];
    [NSApplication sharedApplication].mainMenu = mainMenu;

    /* Main window */
    self.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 300, 360)
                                              styleMask:(NSWindowStyleMaskTitled |
                                                         NSWindowStyleMaskClosable |
                                                         NSWindowStyleMaskMiniaturizable |
                                                         NSWindowStyleMaskResizable)
                                                backing:NSBackingStoreBuffered
                                                  defer:NO];
    self.window.title = @"MacCalc (Native macOS AppKit)";
    self.window.delegate = self;

    NSStackView *root = [[NSStackView alloc] initWithFrame:NSMakeRect(0, 0, 300, 326)];
    root.orientation = NSUserInterfaceLayoutOrientationVertical;
    root.spacing = 8.0;
    root.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

    self.displayField = [NSTextField labelWithString:@"0"];
    self.displayField.font = [NSFont monospacedSystemFontOfSize:28.0 weight:NSFontWeightBold];
    self.displayField.alignment = NSTextAlignmentRight;
    [root addArrangedSubview:self.displayField];

    NSArray<NSArray<NSString *> *> *rows = @[
        @[ @"7", @"8", @"9", @"/" ],
        @[ @"4", @"5", @"6", @"*" ],
        @[ @"1", @"2", @"3", @"-" ],
        @[ @"C", @"0", @"=", @"+" ]
    ];

    for (NSArray<NSString *> *row in rows) {
        NSStackView *rowStack = [[NSStackView alloc] initWithFrame:NSMakeRect(0, 0, 280, 48)];
        rowStack.orientation = NSUserInterfaceLayoutOrientationHorizontal;
        rowStack.spacing = 6.0;
        for (NSString *label in row) {
            NSButton *btn = [NSButton buttonWithTitle:label target:self action:@selector(buttonPressed:)];
            if ([label isEqualToString:@"="]) btn.keyEquivalent = @"\r";
            [rowStack addArrangedSubview:btn];
        }
        [root addArrangedSubview:rowStack];
    }

    [self.window.contentView addSubview:root];
    [self.window center];
    [self.window makeKeyAndOrderFront:nil];
}

- (void)buttonPressed:(NSButton *)sender {
    NSString *key = sender.title;
    if ([key isEqualToString:@"C"]) {
        self.accumulator = 0;
        self.pendingOp = nil;
        self.displayField.stringValue = @"0";
        self.resetOnNextDigit = NO;
        return;
    }

    if ([@[@"+", @"-", @"*", @"/"] containsObject:key]) {
        self.accumulator = self.displayField.doubleValue;
        self.pendingOp = key;
        self.resetOnNextDigit = YES;
        return;
    }

    if ([key isEqualToString:@"="]) {
        double rhs = self.displayField.doubleValue;
        double res = rhs;
        if ([self.pendingOp isEqualToString:@"+"]) res = self.accumulator + rhs;
        else if ([self.pendingOp isEqualToString:@"-"]) res = self.accumulator - rhs;
        else if ([self.pendingOp isEqualToString:@"*"]) res = self.accumulator * rhs;
        else if ([self.pendingOp isEqualToString:@"/"]) res = (rhs != 0.0) ? (self.accumulator / rhs) : 0.0;
        self.displayField.stringValue = [NSString stringWithFormat:@"%g", res];
        self.pendingOp = nil;
        self.resetOnNextDigit = YES;
        return;
    }

    if (self.resetOnNextDigit || [self.displayField.stringValue isEqualToString:@"0"]) {
        self.displayField.stringValue = key;
        self.resetOnNextDigit = NO;
    } else {
        self.displayField.stringValue = [self.displayField.stringValue stringByAppendingString:key];
    }
}

- (void)showAbout:(id)sender {
    (void)sender;
    NSAlert *alert = [[NSAlert alloc] init];
    alert.messageText = @"MacCalc 1.0";
    alert.informativeText = @"Unmodified macOS AppKit binary running seamlessly via MacBridgeAppKit.";
    [alert addButtonWithTitle:@"OK"];
    [alert beginSheetModalForWindow:self.window completionHandler:nil];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    (void)sender;
    return YES;
}

@end

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        MacCalcAppDelegate *delegate = [[MacCalcAppDelegate alloc] init];
        app.delegate = delegate;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        [app run];
    }
    return 0;
}
