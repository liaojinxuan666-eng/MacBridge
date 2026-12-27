#import <Foundation/Foundation.h>
#import "NSView.h"
#import "NSControl.h"

NS_ASSUME_NONNULL_BEGIN

typedef NSString *NSUserInterfaceItemIdentifier;
FOUNDATION_EXPORT NSNotificationName const NSTableViewSelectionDidChangeNotification;

@class NSTableView;

@interface NSTableColumn : NSObject
@property (nonatomic, copy) NSUserInterfaceItemIdentifier identifier;
@property (nonatomic, copy) NSString *title;
@property (nonatomic, assign) CGFloat width;
@property (nonatomic, assign) CGFloat minWidth;
@property (nonatomic, assign) CGFloat maxWidth;
- (instancetype)initWithIdentifier:(NSUserInterfaceItemIdentifier)identifier;
@end

@interface NSTableCellView : NSView
@property (nonatomic, strong, nullable) NSTextField *textField;
@property (nonatomic, strong, nullable) NSImageView *imageView;
@property (nonatomic, strong, nullable) id objectValue;
@property (nonatomic, copy, nullable) NSUserInterfaceItemIdentifier identifier;
@end

@protocol NSTableViewDataSource <NSObject>
@optional
- (NSInteger)numberOfRowsInTableView:(NSTableView *)tableView;
- (nullable id)tableView:(NSTableView *)tableView objectValueForTableColumn:(nullable NSTableColumn *)tableColumn row:(NSInteger)row;
@end

@protocol NSTableViewDelegate <NSObject>
@optional
- (nullable NSView *)tableView:(NSTableView *)tableView viewForTableColumn:(nullable NSTableColumn *)tableColumn row:(NSInteger)row;
- (CGFloat)tableView:(NSTableView *)tableView heightOfRow:(NSInteger)row;
- (void)tableViewSelectionDidChange:(NSNotification *)notification;
- (BOOL)tableView:(NSTableView *)tableView shouldSelectRow:(NSInteger)row;
@end

@interface NSTableView : NSControl

@property (nonatomic, weak, nullable) id<NSTableViewDataSource> dataSource;
@property (nonatomic, weak, nullable) id<NSTableViewDelegate> delegate;
@property (nonatomic, readonly) NSArray<NSTableColumn *> *tableColumns;
@property (nonatomic, readonly) NSInteger numberOfRows;
@property (nonatomic, readonly) NSInteger selectedRow;
@property (nonatomic, assign) CGFloat rowHeight;
@property (nonatomic, assign) BOOL usesAlternatingRowBackgroundColors;
@property (nonatomic, assign) BOOL allowsMultipleSelection;
@property (nonatomic, nullable) SEL doubleAction;

- (void)addTableColumn:(NSTableColumn *)tableColumn;
- (void)removeTableColumn:(NSTableColumn *)tableColumn;
- (nullable NSTableColumn *)tableColumnWithIdentifier:(NSUserInterfaceItemIdentifier)identifier;
- (void)reloadData;
- (void)selectRowIndexes:(NSIndexSet *)indexes byExtendingSelection:(BOOL)extend;
- (void)deselectAll:(nullable id)sender;
- (nullable __kindof NSView *)makeViewWithIdentifier:(NSUserInterfaceItemIdentifier)identifier owner:(nullable id)owner;

@end

@interface NSOutlineView : NSTableView
@property (nonatomic, weak, nullable) NSTableColumn *outlineTableColumn;
- (void)expandItem:(nullable id)item;
- (void)collapseItem:(nullable id)item;
- (void)reloadItem:(nullable id)item reloadChildren:(BOOL)reloadChildren;
@end

NS_ASSUME_NONNULL_END
