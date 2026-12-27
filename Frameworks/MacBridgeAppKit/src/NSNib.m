#import "NSNib.h"
#import "NSApplication.h"
#import "NSWindow.h"
#import "NSView.h"
#import "NSControl.h"
#import "NSMenu.h"
#import "NSTableView.h"
#import "NSTabView.h"

/*
 * Internal Interface Builder archive surrogate classes decoded from macOS `keyedobjects.nib`.
 */

@interface MBIBCustomObject : NSObject <NSCoding>
@property (nonatomic, copy) NSString *className;
@end

@implementation MBIBCustomObject
- (instancetype)initWithCoder:(NSCoder *)coder {
    self = [super init];
    if (self) {
        _className = [coder decodeObjectForKey:@"NSClassName"] ?: @"NSObject";
    }
    return self;
}
- (void)encodeWithCoder:(NSCoder *)coder { (void)coder; }
@end

@interface MBIBOutletConnector : NSObject <NSCoding>
@property (nonatomic, strong) id source;
@property (nonatomic, strong) id destination;
@property (nonatomic, copy) NSString *label;
@end

@implementation MBIBOutletConnector
- (instancetype)initWithCoder:(NSCoder *)coder {
    self = [super init];
    if (self) {
        _source = [coder decodeObjectForKey:@"NSSource"];
        _destination = [coder decodeObjectForKey:@"NSDestination"];
        _label = [coder decodeObjectForKey:@"NSLabel"];
    }
    return self;
}
- (void)encodeWithCoder:(NSCoder *)coder { (void)coder; }

- (void)establishConnectionWithOwner:(id)owner {
    id src = self.source;
    id dst = self.destination;
    if ([src isKindOfClass:[MBIBCustomObject class]] && [((MBIBCustomObject *)src).className isEqualToString:@"NSApplication"]) {
        src = owner ?: [NSApplication sharedApplication];
    }
    if (src && dst && self.label.length > 0) {
        @try {
            [src setValue:dst forKey:self.label];
        } @catch (NSException *ex) {
            (void)ex;
        }
    }
}
@end

@interface MBIBActionConnector : NSObject <NSCoding>
@property (nonatomic, strong) id source;
@property (nonatomic, strong) id destination;
@property (nonatomic, copy) NSString *label;
@end

@implementation MBIBActionConnector
- (instancetype)initWithCoder:(NSCoder *)coder {
    self = [super init];
    if (self) {
        _source = [coder decodeObjectForKey:@"NSSource"];
        _destination = [coder decodeObjectForKey:@"NSDestination"];
        _label = [coder decodeObjectForKey:@"NSLabel"];
    }
    return self;
}
- (void)encodeWithCoder:(NSCoder *)coder { (void)coder; }

- (void)establishConnectionWithOwner:(id)owner {
    (void)owner;
    if (!self.source || self.label.length == 0) return;
    SEL sel = NSSelectorFromString(self.label);
    if ([self.source respondsToSelector:@selector(setAction:)]) {
        [(NSControl *)self.source setAction:sel];
    }
    if (self.destination && [self.source respondsToSelector:@selector(setTarget:)]) {
        [(NSControl *)self.source setTarget:self.destination];
    }
}
@end

@interface MBWindowTemplate : NSObject <NSCoding>
@property (nonatomic, copy) NSString *title;
@property (nonatomic, assign) CGRect windowRect;
@property (nonatomic, assign) NSWindowStyleMask styleMask;
@property (nonatomic, strong, nullable) NSView *contentView;
@property (nonatomic, assign) BOOL visibleAtLaunch;
@end

@implementation MBWindowTemplate
- (instancetype)initWithCoder:(NSCoder *)coder {
    self = [super init];
    if (self) {
        _title = [coder decodeObjectForKey:@"NSWindowTitle"] ?: @"Window";
        _styleMask = (NSWindowStyleMask)[coder decodeIntegerForKey:@"NSWindowStyleMask"];
        if (_styleMask == 0) {
            _styleMask = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
        }
        NSString *rectStr = [coder decodeObjectForKey:@"NSWindowRect"];
        _windowRect = rectStr.length > 0 ? CGRectFromString(rectStr) : CGRectMake(32, 32, 420, 320);
        if (_windowRect.size.width < 120 || _windowRect.size.height < 100) {
            _windowRect = CGRectMake(32, 32, 420, 320);
        }
        _contentView = [coder decodeObjectForKey:@"NSWindowView"];
        _visibleAtLaunch = YES;
    }
    return self;
}
- (void)encodeWithCoder:(NSCoder *)coder { (void)coder; }

- (NSWindow *)instantiateWindow {
    NSWindow *win = [[NSWindow alloc] initWithContentRect:self.windowRect
                                                styleMask:self.styleMask
                                                  backing:NSBackingStoreBuffered
                                                    defer:NO];
    win.title = self.title;
    if ([self.contentView isKindOfClass:[NSView class]]) {
        win.contentView = self.contentView;
    }
    return win;
}
@end

@interface MBIBObjectData : NSObject <NSCoding>
@property (nonatomic, strong, nullable) NSArray *topLevelObjects;
@property (nonatomic, strong, nullable) NSArray *connections;
@property (nonatomic, strong, nullable) NSArray *visibleWindows;
@end

@implementation MBIBObjectData
- (instancetype)initWithCoder:(NSCoder *)coder {
    self = [super init];
    if (self) {
        _topLevelObjects = [coder decodeObjectForKey:@"NSObjectsKeys"];
        _connections     = [coder decodeObjectForKey:@"NSConnections"];
        _visibleWindows  = [coder decodeObjectForKey:@"NSVisibleWindows"];
    }
    return self;
}
- (void)encodeWithCoder:(NSCoder *)coder { (void)coder; }
@end

@interface NSNib ()
@property (nonatomic, strong) NSData *nibData;
@property (nonatomic, strong) NSBundle *bundle;
@end

@implementation NSNib

- (nullable instancetype)initWithNibNamed:(NSString *)nibName bundle:(nullable NSBundle *)bundle {
    NSBundle *b = bundle ?: [NSBundle mainBundle];
    NSString *clean = [nibName stringByDeletingPathExtension];
    NSString *path = [b pathForResource:clean ofType:@"nib"];
    if (!path) return nil;

    BOOL isDir = NO;
    if ([[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&isDir] && isDir) {
        NSString *keyed = [path stringByAppendingPathComponent:@"keyedobjects.nib"];
        if ([[NSFileManager defaultManager] fileExistsAtPath:keyed]) {
            path = keyed;
        }
    }
    NSData *data = [NSData dataWithContentsOfFile:path];
    if (!data) return nil;
    return [self initWithNibData:data bundle:b];
}

- (nullable instancetype)initWithNibData:(NSData *)nibData bundle:(nullable NSBundle *)bundle {
    if (!nibData.length) return nil;
    self = [super init];
    if (self) {
        _nibData = nibData;
        _bundle = bundle ?: [NSBundle mainBundle];
    }
    return self;
}

- (BOOL)instantiateWithOwner:(nullable id)owner topLevelObjects:(NSArray * _Nullable * _Nullable)topLevelObjects {
    NSError *err = nil;
    NSKeyedUnarchiver *unarchiver = [[NSKeyedUnarchiver alloc] initForReadingFromData:self.nibData error:&err];
    if (!unarchiver) return NO;
    unarchiver.requiresSecureCoding = NO;

    /* Map Interface Builder macOS archive classes onto MacBridgeAppKit surrogates */
    [unarchiver setClass:[MBIBObjectData class]      forClassName:@"NSIBObjectData"];
    [unarchiver setClass:[MBIBCustomObject class]    forClassName:@"NSCustomObject"];
    [unarchiver setClass:[MBIBOutletConnector class] forClassName:@"NSNibOutletConnector"];
    [unarchiver setClass:[MBIBActionConnector class] forClassName:@"NSNibControlConnector"];
    [unarchiver setClass:[MBWindowTemplate class]    forClassName:@"NSWindowTemplate"];

    id root = [unarchiver decodeObjectForKey:@"IB.objectdata"];
    [unarchiver finishDecoding];

    if (![root isKindOfClass:[MBIBObjectData class]]) {
        return NO;
    }

    MBIBObjectData *ibData = (MBIBObjectData *)root;
    NSMutableArray *instantiated = [NSMutableArray array];

    for (id obj in ibData.topLevelObjects) {
        if ([obj isKindOfClass:[MBWindowTemplate class]]) {
            NSWindow *w = [(MBWindowTemplate *)obj instantiateWindow];
            [instantiated addObject:w];
            [w makeKeyAndOrderFront:nil];
        } else if ([obj isKindOfClass:[NSMenu class]]) {
            [instantiated addObject:obj];
            [NSApplication sharedApplication].mainMenu = (NSMenu *)obj;
        } else if ([obj isKindOfClass:[MBIBCustomObject class]]) {
            Class cls = NSClassFromString(((MBIBCustomObject *)obj).className);
            if (cls && cls != [NSApplication class]) {
                id instance = [[cls alloc] init];
                if (instance) [instantiated addObject:instance];
            }
        } else if (obj) {
            [instantiated addObject:obj];
        }
    }

    for (id conn in ibData.connections) {
        if ([conn isKindOfClass:[MBIBOutletConnector class]]) {
            [(MBIBOutletConnector *)conn establishConnectionWithOwner:owner];
        } else if ([conn isKindOfClass:[MBIBActionConnector class]]) {
            [(MBIBActionConnector *)conn establishConnectionWithOwner:owner];
        }
    }

    if (topLevelObjects) {
        *topLevelObjects = [instantiated copy];
    }
    return YES;
}

@end

@implementation MBNibLoader

+ (BOOL)loadMainNibNamed:(NSString *)nibName fromBundle:(NSBundle *)bundle owner:(id)owner {
    if (!nibName.length) return NO;
    NSNib *nib = [[NSNib alloc] initWithNibNamed:nibName bundle:bundle];
    if (!nib) return NO;
    NSArray *topLevel = nil;
    return [nib instantiateWithOwner:owner topLevelObjects:&topLevel];
}

@end
