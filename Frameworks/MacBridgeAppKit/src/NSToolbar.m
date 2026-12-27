#import "NSToolbar.h"
#import "NSApplication.h"

NSToolbarItemIdentifier const NSToolbarSpaceItemIdentifier         = @"NSToolbarSpaceItem";
NSToolbarItemIdentifier const NSToolbarFlexibleSpaceItemIdentifier = @"NSToolbarFlexibleSpaceItem";

@interface NSToolbarItem ()
@property (nonatomic, copy, readwrite) NSToolbarItemIdentifier itemIdentifier;
@end

@implementation NSToolbarItem

- (instancetype)initWithItemIdentifier:(NSToolbarItemIdentifier)itemIdentifier {
    self = [super init];
    if (self) {
        _itemIdentifier = [itemIdentifier copy] ?: @"";
        _label = @"";
        _paletteLabel = @"";
        _enabled = YES;
    }
    return self;
}

@end

@interface NSToolbar ()
@property (nonatomic, copy, readwrite) NSToolbarIdentifier identifier;
@property (nonatomic, strong) NSMutableArray<NSToolbarItem *> *itemsStorage;
@end

@implementation NSToolbar

- (instancetype)initWithIdentifier:(NSToolbarIdentifier)identifier {
    self = [super init];
    if (self) {
        _identifier = [identifier copy] ?: @"Toolbar";
        _itemsStorage = [NSMutableArray array];
        _visible = YES;
        _displayMode = NSToolbarDisplayModeIconAndLabel;
    }
    return self;
}

- (void)setDelegate:(id<NSToolbarDelegate>)delegate {
    _delegate = delegate;
    [self mb_populateDefaultItems];
}

- (void)mb_populateDefaultItems {
    [self.itemsStorage removeAllObjects];
    if ([self.delegate respondsToSelector:@selector(toolbarDefaultItemIdentifiers:)]) {
        NSArray<NSToolbarItemIdentifier> *ids = [self.delegate toolbarDefaultItemIdentifiers:self];
        for (NSUInteger i = 0; i < ids.count; ++i) {
            [self insertItemWithItemIdentifier:ids[i] atIndex:(NSInteger)i];
        }
    }
}

- (NSArray<NSToolbarItem *> *)items {
    return [self.itemsStorage copy];
}

- (void)insertItemWithItemIdentifier:(NSToolbarItemIdentifier)itemIdentifier atIndex:(NSInteger)index {
    if (!itemIdentifier) return;
    NSToolbarItem *item = nil;
    if ([itemIdentifier isEqualToString:NSToolbarSpaceItemIdentifier] ||
        [itemIdentifier isEqualToString:NSToolbarFlexibleSpaceItemIdentifier]) {
        item = [[NSToolbarItem alloc] initWithItemIdentifier:itemIdentifier];
    } else if ([self.delegate respondsToSelector:@selector(toolbar:itemForItemIdentifier:willBeInsertedIntoToolbar:)]) {
        item = [self.delegate toolbar:self itemForItemIdentifier:itemIdentifier willBeInsertedIntoToolbar:YES];
    }
    if (!item) return;
    NSUInteger idx = (index < 0) ? 0 : MIN((NSUInteger)index, self.itemsStorage.count);
    [self.itemsStorage insertObject:item atIndex:idx];
}

- (void)removeItemAtIndex:(NSInteger)index {
    if (index >= 0 && (NSUInteger)index < self.itemsStorage.count) {
        [self.itemsStorage removeObjectAtIndex:(NSUInteger)index];
    }
}

- (void)validateVisibleItems {}

- (UIView *)mb_buildToolbarStripViewWithWidth:(CGFloat)width {
    UIView *strip = [[UIView alloc] initWithFrame:CGRectMake(0, 0, width, 40.0)];
    strip.autoresizingMask = UIViewAutoresizingFlexibleWidth;
    strip.backgroundColor = [UIColor secondarySystemBackgroundColor];

    UIStackView *stack = [[UIStackView alloc] initWithFrame:CGRectInset(strip.bounds, 10.0, 4.0)];
    stack.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    stack.axis = UILayoutConstraintAxisHorizontal;
    stack.spacing = 8.0;
    stack.alignment = UIStackViewAlignmentCenter;
    stack.distribution = UIStackViewDistributionFill;

    for (NSToolbarItem *item in self.itemsStorage) {
        if ([item.itemIdentifier isEqualToString:NSToolbarFlexibleSpaceItemIdentifier]) {
            UIView *spacer = [[UIView alloc] init];
            [spacer setContentHuggingPriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
            [stack addArrangedSubview:spacer];
            continue;
        }
        if ([item.itemIdentifier isEqualToString:NSToolbarSpaceItemIdentifier]) {
            UIView *gap = [[UIView alloc] init];
            [gap.widthAnchor constraintEqualToConstant:12.0].active = YES;
            [stack addArrangedSubview:gap];
            continue;
        }
        if (item.view) {
            item.view.mb_uiView.translatesAutoresizingMaskIntoConstraints = NO;
            [item.view.mb_uiView.heightAnchor constraintEqualToConstant:28.0].active = YES;
            [stack addArrangedSubview:item.view.mb_uiView];
            continue;
        }

        UIButton *btn = [UIButton buttonWithType:UIButtonTypeSystem];
        btn.enabled = item.enabled;
        btn.titleLabel.font = [UIFont systemFontOfSize:12.0 weight:UIFontWeightMedium];
        btn.backgroundColor = [UIColor tertiarySystemFillColor];
        btn.layer.cornerRadius = 6.0;
        btn.contentEdgeInsets = UIEdgeInsetsMake(4, 8, 4, 8);
        if (item.image.mb_uiImage) {
            [btn setImage:item.image.mb_uiImage forState:UIControlStateNormal];
        }
        if (item.label.length > 0 && self.displayMode != NSToolbarDisplayModeIconOnly) {
            [btn setTitle:item.label forState:UIControlStateNormal];
        }
        __weak NSToolbarItem *weakItem = item;
        [btn addAction:[UIAction actionWithHandler:^(__kindof UIAction * _Nonnull action) {
            (void)action;
            NSToolbarItem *strong = weakItem;
            if (strong && strong.action) {
                [[NSApplication sharedApplication] sendAction:strong.action to:strong.target from:strong];
            }
        }] forControlEvents:UIControlEventTouchUpInside];
        [stack addArrangedSubview:btn];
    }

    UIView *sep = [[UIView alloc] initWithFrame:CGRectMake(0, 39.5, width, 0.5)];
    sep.autoresizingMask = UIViewAutoresizingFlexibleWidth;
    sep.backgroundColor = [UIColor separatorColor];
    [strip addSubview:stack];
    [strip addSubview:sep];
    return strip;
}

@end
