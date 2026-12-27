#import "NSTableView.h"
#import "NSApplication.h"

NSNotificationName const NSTableViewSelectionDidChangeNotification = @"NSTableViewSelectionDidChangeNotification";

@implementation NSTableColumn

- (instancetype)initWithIdentifier:(NSUserInterfaceItemIdentifier)identifier {
    self = [super init];
    if (self) {
        _identifier = [identifier copy] ?: @"";
        _title = [_identifier copy];
        _width = 140.0;
        _minWidth = 40.0;
        _maxWidth = 2000.0;
    }
    return self;
}

@end

@implementation NSTableCellView

- (instancetype)initWithFrame:(NSRect)frameRect {
    self = [super initWithFrame:frameRect];
    if (self) {
        _textField = [NSTextField labelWithString:@""];
        _textField.frame = NSMakeRect(10, 4, MAX(40, frameRect.size.width - 20), MAX(20, frameRect.size.height - 8));
        _textField.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        [self addSubview:_textField];
    }
    return self;
}

- (BOOL)isFlipped { return YES; }

@end

@interface NSTableView () <UITableViewDataSource, UITableViewDelegate>
@property (nonatomic, strong) UITableView *uiTableView;
@property (nonatomic, strong) NSMutableArray<NSTableColumn *> *columnsStorage;
@property (nonatomic, assign, readwrite) NSInteger selectedRow;
@end

@implementation NSTableView

- (instancetype)initWithFrame:(NSRect)frameRect {
    UITableView *tv = [[UITableView alloc] initWithFrame:frameRect style:UITableViewStylePlain];
    tv.backgroundColor = [UIColor systemBackgroundColor];
    tv.separatorInset = UIEdgeInsetsMake(0, 12, 0, 12);
    self = [super mb_initWithUIView:tv frame:frameRect];
    if (self) {
        _uiTableView = tv;
        _columnsStorage = [NSMutableArray array];
        _selectedRow = -1;
        _rowHeight = 36.0;
        tv.dataSource = self;
        tv.delegate = self;
        tv.rowHeight = _rowHeight;
    }
    return self;
}

- (BOOL)isFlipped { return YES; }

- (NSArray<NSTableColumn *> *)tableColumns {
    return [self.columnsStorage copy];
}

- (void)addTableColumn:(NSTableColumn *)tableColumn {
    if (tableColumn) [self.columnsStorage addObject:tableColumn];
}

- (void)removeTableColumn:(NSTableColumn *)tableColumn {
    [self.columnsStorage removeObject:tableColumn];
}

- (nullable NSTableColumn *)tableColumnWithIdentifier:(NSUserInterfaceItemIdentifier)identifier {
    for (NSTableColumn *col in self.columnsStorage) {
        if ([col.identifier isEqualToString:identifier]) return col;
    }
    return nil;
}

- (void)setRowHeight:(CGFloat)rowHeight {
    _rowHeight = MAX(20.0, rowHeight);
    self.uiTableView.rowHeight = _rowHeight;
}

- (void)setAllowsMultipleSelection:(BOOL)flag {
    _allowsMultipleSelection = flag;
    self.uiTableView.allowsMultipleSelection = flag;
}

- (NSInteger)numberOfRows {
    if ([self.dataSource respondsToSelector:@selector(numberOfRowsInTableView:)]) {
        return [self.dataSource numberOfRowsInTableView:self];
    }
    return 0;
}

- (void)reloadData {
    dispatch_async(dispatch_get_main_queue(), ^{
        [self.uiTableView reloadData];
    });
}

- (void)selectRowIndexes:(NSIndexSet *)indexes byExtendingSelection:(BOOL)extend {
    if (!extend) [self deselectAll:nil];
    NSUInteger first = indexes.firstIndex;
    if (first != NSNotFound && (NSInteger)first < self.numberOfRows) {
        self.selectedRow = (NSInteger)first;
        NSIndexPath *ip = [NSIndexPath indexPathForRow:(NSInteger)first inSection:0];
        [self.uiTableView selectRowAtIndexPath:ip animated:YES scrollPosition:UITableViewScrollPositionNone];
    }
}

- (void)deselectAll:(nullable id)sender {
    (void)sender;
    self.selectedRow = -1;
    for (NSIndexPath *ip in self.uiTableView.indexPathsForSelectedRows) {
        [self.uiTableView deselectRowAtIndexPath:ip animated:NO];
    }
}

- (nullable __kindof NSView *)makeViewWithIdentifier:(NSUserInterfaceItemIdentifier)identifier owner:(nullable id)owner {
    (void)owner;
    NSTableCellView *cell = [[NSTableCellView alloc] initWithFrame:NSMakeRect(0, 0, MAX(120, self.frame.size.width), self.rowHeight)];
    cell.identifier = identifier;
    return cell;
}

/* ---- UITableViewDataSource / Delegate ---- */

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
    (void)tableView; (void)section;
    return self.numberOfRows;
}

- (CGFloat)tableView:(UITableView *)tableView heightForRowAtIndexPath:(NSIndexPath *)indexPath {
    (void)tableView;
    if ([self.delegate respondsToSelector:@selector(tableView:heightOfRow:)]) {
        return [self.delegate tableView:self heightOfRow:indexPath.row];
    }
    return self.rowHeight;
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
    static NSString *kReuse = @"MBTableViewCell";
    UITableViewCell *cell = [tableView dequeueReusableCellWithIdentifier:kReuse];
    if (!cell) {
        cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:kReuse];
    }

    for (UIView *sub in cell.contentView.subviews) {
        [sub removeFromSuperview];
    }
    cell.textLabel.text = nil;

    if (self.usesAlternatingRowBackgroundColors) {
        cell.backgroundColor = (indexPath.row % 2 == 0)
            ? [UIColor systemBackgroundColor]
            : [UIColor secondarySystemBackgroundColor];
    } else {
        cell.backgroundColor = [UIColor systemBackgroundColor];
    }

    NSArray<NSTableColumn *> *cols = self.columnsStorage;
    if (cols.count == 0) {
        NSTableColumn *fallback = [[NSTableColumn alloc] initWithIdentifier:@"main"];
        cols = @[ fallback ];
    }

    /* Multi-column horizontal row layout inside the UITableViewCell */
    CGFloat totalW = MAX(200.0, tableView.bounds.size.width);
    CGFloat colW = totalW / (CGFloat)cols.count;
    CGFloat rowH = [self tableView:tableView heightForRowAtIndexPath:indexPath];

    for (NSUInteger c = 0; c < cols.count; ++c) {
        NSTableColumn *col = cols[c];
        CGRect slotFrame = CGRectMake(colW * (CGFloat)c, 0, colW, rowH);

        if ([self.delegate respondsToSelector:@selector(tableView:viewForTableColumn:row:)]) {
            NSView *v = [self.delegate tableView:self viewForTableColumn:col row:indexPath.row];
            if (v) {
                v.mb_uiView.frame = slotFrame;
                [cell.contentView addSubview:v.mb_uiView];
                continue;
            }
        }

        if ([self.dataSource respondsToSelector:@selector(tableView:objectValueForTableColumn:row:)]) {
            id obj = [self.dataSource tableView:self objectValueForTableColumn:col row:indexPath.row];
            UILabel *lbl = [[UILabel alloc] initWithFrame:CGRectInset(slotFrame, 10, 2)];
            lbl.font = [UIFont systemFontOfSize:13.0];
            lbl.textColor = [UIColor labelColor];
            lbl.text = obj ? [obj description] : @"";
            [cell.contentView addSubview:lbl];
        }
    }

    return cell;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath {
    (void)tableView;
    if ([self.delegate respondsToSelector:@selector(tableView:shouldSelectRow:)]) {
        if (![self.delegate tableView:self shouldSelectRow:indexPath.row]) {
            [tableView deselectRowAtIndexPath:indexPath animated:NO];
            return;
        }
    }
    self.selectedRow = indexPath.row;
    NSNotification *note = [NSNotification notificationWithName:NSTableViewSelectionDidChangeNotification object:self];
    if ([self.delegate respondsToSelector:@selector(tableViewSelectionDidChange:)]) {
        [self.delegate tableViewSelectionDidChange:note];
    }
    [[NSNotificationCenter defaultCenter] postNotification:note];
    if (self.action) {
        [self sendAction:self.action to:self.target];
    }
}

@end

@implementation NSOutlineView
- (void)expandItem:(nullable id)item { (void)item; [self reloadData]; }
- (void)collapseItem:(nullable id)item { (void)item; [self reloadData]; }
- (void)reloadItem:(nullable id)item reloadChildren:(BOOL)reloadChildren { (void)item; (void)reloadChildren; [self reloadData]; }
@end
