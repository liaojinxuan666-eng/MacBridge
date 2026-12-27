#import <Foundation/Foundation.h>
#import "NSView.h"

NS_ASSUME_NONNULL_BEGIN

@class NSTabView;

@interface NSTabViewItem : NSObject
@property (nonatomic, strong, nullable) id identifier;
@property (nonatomic, copy) NSString *label;
@property (nonatomic, strong, nullable) NSView *view;
@property (nonatomic, strong, nullable) NSViewController *viewController;
- (instancetype)initWithIdentifier:(nullable id)identifier;
+ (instancetype)tabViewItemWithViewController:(NSViewController *)viewController;
@end

@protocol NSTabViewDelegate <NSObject>
@optional
- (void)tabView:(NSTabView *)tabView willSelectTabViewItem:(nullable NSTabViewItem *)tabViewItem;
- (void)tabView:(NSTabView *)tabView didSelectTabViewItem:(nullable NSTabViewItem *)tabViewItem;
@end

@interface NSTabView : NSView
@property (nonatomic, weak, nullable) id<NSTabViewDelegate> delegate;
@property (nonatomic, readonly) NSArray<NSTabViewItem *> *tabViewItems;
@property (nonatomic, readonly) NSInteger numberOfTabViewItems;
@property (nonatomic, readonly, nullable) NSTabViewItem *selectedTabViewItem;

- (void)addTabViewItem:(NSTabViewItem *)tabViewItem;
- (void)removeTabViewItem:(NSTabViewItem *)tabViewItem;
- (void)selectTabViewItemAtIndex:(NSInteger)index;
- (void)selectTabViewItemWithIdentifier:(id)identifier;
- (void)selectTabViewItem:(nullable NSTabViewItem *)tabViewItem;
@end

NS_ASSUME_NONNULL_END
