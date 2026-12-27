#import "NSMenu.h"
#import "NSApplication.h"

@interface NSMenuItem ()
@property (nonatomic, assign, readwrite, getter=isSeparatorItem) BOOL separatorItem;
@end

@implementation NSMenuItem

+ (NSMenuItem *)separatorItem {
    NSMenuItem *item = [[NSMenuItem alloc] init];
    item.separatorItem = YES;
    item.title = @"";
    item.enabled = NO;
    return item;
}

- (instancetype)init {
    return [self initWithTitle:@"" action:nil keyEquivalent:@""];
}

- (instancetype)initWithTitle:(NSString *)string action:(nullable SEL)selector keyEquivalent:(NSString *)charCode {
    self = [super init];
    if (self) {
        _title = [string copy] ?: @"";
        _action = selector;
        _keyEquivalent = [charCode copy] ?: @"";
        _keyEquivalentModifierMask = charCode.length > 0 ? NSEventModifierFlagCommand : 0;
        _enabled = YES;
    }
    return self;
}

@end

@interface NSMenu ()
@property (nonatomic, strong) NSMutableArray<NSMenuItem *> *mutableItems;
@end

@implementation NSMenu

- (instancetype)init {
    return [self initWithTitle:@""];
}

- (instancetype)initWithTitle:(NSString *)title {
    self = [super init];
    if (self) {
        _title = [title copy] ?: @"";
        _mutableItems = [NSMutableArray array];
    }
    return self;
}

- (NSArray<NSMenuItem *> *)itemArray {
    return [self.mutableItems copy];
}

- (NSInteger)numberOfItems {
    return (NSInteger)self.mutableItems.count;
}

- (void)addItem:(NSMenuItem *)newItem {
    if (newItem) [self.mutableItems addObject:newItem];
}

- (NSMenuItem *)addItemWithTitle:(NSString *)string action:(nullable SEL)selector keyEquivalent:(NSString *)charCode {
    NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:string action:selector keyEquivalent:charCode];
    [self addItem:item];
    return item;
}

- (void)insertItem:(NSMenuItem *)newItem atIndex:(NSInteger)index {
    if (!newItem) return;
    NSUInteger idx = (index < 0) ? 0 : MIN((NSUInteger)index, self.mutableItems.count);
    [self.mutableItems insertObject:newItem atIndex:idx];
}

- (void)removeItem:(NSMenuItem *)item {
    [self.mutableItems removeObject:item];
}

- (void)removeAllItems {
    [self.mutableItems removeAllObjects];
}

- (nullable NSMenuItem *)itemAtIndex:(NSInteger)index {
    if (index < 0 || (NSUInteger)index >= self.mutableItems.count) return nil;
    return self.mutableItems[(NSUInteger)index];
}

- (nullable NSMenuItem *)itemWithTitle:(NSString *)title {
    for (NSMenuItem *item in self.mutableItems) {
        if ([item.title isEqualToString:title]) return item;
    }
    return nil;
}

- (UIMenu *)mb_buildUIMenu {
    NSMutableArray<UIMenuElement *> *elements = [NSMutableArray array];
    for (NSMenuItem *item in self.mutableItems) {
        if (item.hidden || item.separatorItem) continue;
        if (item.submenu) {
            [elements addObject:[item.submenu mb_buildUIMenu]];
        } else {
            __weak NSMenuItem *weakItem = item;
            UIAction *act = [UIAction actionWithTitle:item.title image:nil identifier:nil handler:^(__kindof UIAction * _Nonnull action) {
                (void)action;
                NSMenuItem *strongItem = weakItem;
                if (strongItem && strongItem.action) {
                    [[NSApplication sharedApplication] sendAction:strongItem.action to:strongItem.target from:strongItem];
                }
            }];
            if (!item.enabled) {
                act.attributes = UIMenuElementAttributesDisabled;
            }
            if (item.state == NSControlStateValueOn) {
                act.state = UIMenuElementStateOn;
            }
            [elements addObject:act];
        }
    }
    return [UIMenu menuWithTitle:self.title children:elements];
}

@end
