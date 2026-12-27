#import "NSTabView.h"

@implementation NSTabViewItem

- (instancetype)initWithIdentifier:(nullable id)identifier {
    self = [super init];
    if (self) {
        _identifier = identifier;
        _label = identifier ? [identifier description] : @"Tab";
    }
    return self;
}

+ (instancetype)tabViewItemWithViewController:(NSViewController *)viewController {
    NSTabViewItem *item = [[NSTabViewItem alloc] initWithIdentifier:viewController.title ?: @"Tab"];
    item.viewController = viewController;
    item.view = viewController.view;
    if (viewController.title.length > 0) item.label = viewController.title;
    return item;
}

@end

@interface NSTabView ()
@property (nonatomic, strong) NSMutableArray<NSTabViewItem *> *itemsStorage;
@property (nonatomic, strong) UISegmentedControl *tabStrip;
@property (nonatomic, strong) UIView *contentContainer;
@property (nonatomic, strong, readwrite, nullable) NSTabViewItem *selectedTabViewItem;
@end

@implementation NSTabView

- (instancetype)initWithFrame:(NSRect)frameRect {
    UIView *root = [[UIView alloc] initWithFrame:frameRect];
    self = [super mb_initWithUIView:root frame:frameRect];
    if (self) {
        _itemsStorage = [NSMutableArray array];
        _tabStrip = [[UISegmentedControl alloc] initWithFrame:CGRectMake(8, 6, MAX(120, frameRect.size.width - 16), 30)];
        _tabStrip.autoresizingMask = UIViewAutoresizingFlexibleWidth;
        [_tabStrip addTarget:self action:@selector(mb_segmentPicked) forControlEvents:UIControlEventValueChanged];
        [root addSubview:_tabStrip];

        _contentContainer = [[UIView alloc] initWithFrame:CGRectMake(0, 42, frameRect.size.width, MAX(40, frameRect.size.height - 42))];
        _contentContainer.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        [root addSubview:_contentContainer];
    }
    return self;
}

- (BOOL)isFlipped { return YES; }

- (NSArray<NSTabViewItem *> *)tabViewItems { return [self.itemsStorage copy]; }
- (NSInteger)numberOfTabViewItems { return (NSInteger)self.itemsStorage.count; }

- (void)addTabViewItem:(NSTabViewItem *)tabViewItem {
    if (!tabViewItem) return;
    [self.itemsStorage addObject:tabViewItem];
    [self.tabStrip insertSegmentWithTitle:tabViewItem.label ?: @"Tab"
                                  atIndex:self.itemsStorage.count - 1
                                 animated:NO];
    if (self.itemsStorage.count == 1) {
        [self selectTabViewItemAtIndex:0];
    }
}

- (void)removeTabViewItem:(NSTabViewItem *)tabViewItem {
    NSUInteger idx = [self.itemsStorage indexOfObject:tabViewItem];
    if (idx == NSNotFound) return;
    [self.itemsStorage removeObjectAtIndex:idx];
    [self.tabStrip removeSegmentAtIndex:idx animated:NO];
    if (self.selectedTabViewItem == tabViewItem) {
        self.selectedTabViewItem = nil;
        if (self.itemsStorage.count > 0) [self selectTabViewItemAtIndex:0];
    }
}

- (void)selectTabViewItemAtIndex:(NSInteger)index {
    if (index < 0 || (NSUInteger)index >= self.itemsStorage.count) return;
    [self selectTabViewItem:self.itemsStorage[(NSUInteger)index]];
}

- (void)selectTabViewItemWithIdentifier:(id)identifier {
    for (NSTabViewItem *item in self.itemsStorage) {
        if ([item.identifier isEqual:identifier]) {
            [self selectTabViewItem:item];
            return;
        }
    }
}

- (void)selectTabViewItem:(nullable NSTabViewItem *)tabViewItem {
    if (!tabViewItem) return;
    NSUInteger idx = [self.itemsStorage indexOfObject:tabViewItem];
    if (idx == NSNotFound) return;

    if ([self.delegate respondsToSelector:@selector(tabView:willSelectTabViewItem:)]) {
        [self.delegate tabView:self willSelectTabViewItem:tabViewItem];
    }

    for (UIView *sub in self.contentContainer.subviews) {
        [sub removeFromSuperview];
    }
    self.selectedTabViewItem = tabViewItem;
    self.tabStrip.selectedSegmentIndex = (NSInteger)idx;

    NSView *v = tabViewItem.view ?: tabViewItem.viewController.view;
    if (v) {
        v.mb_uiView.frame = self.contentContainer.bounds;
        v.mb_uiView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        [self.contentContainer addSubview:v.mb_uiView];
    }

    if ([self.delegate respondsToSelector:@selector(tabView:didSelectTabViewItem:)]) {
        [self.delegate tabView:self didSelectTabViewItem:tabViewItem];
    }
}

- (void)mb_segmentPicked {
    [self selectTabViewItemAtIndex:self.tabStrip.selectedSegmentIndex];
}

@end
