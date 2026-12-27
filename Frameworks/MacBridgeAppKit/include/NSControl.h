#import <Foundation/Foundation.h>
#import "NSView.h"
#import "NSMenu.h"

NS_ASSUME_NONNULL_BEGIN

@interface NSControl : NSView
@property (nonatomic, weak, nullable) id target;
@property (nonatomic, nullable) SEL action;
@property (nonatomic, assign) NSInteger tag;
@property (nonatomic, assign, getter=isEnabled) BOOL enabled;
@property (nonatomic, copy) NSString *stringValue;
@property (nonatomic, assign) NSInteger integerValue;
@property (nonatomic, assign) int intValue;
@property (nonatomic, assign) double doubleValue;
@property (nonatomic, assign) float floatValue;
@property (nonatomic, strong, nullable) NSFont *font;
@property (nonatomic, assign) NSTextAlignment alignment;
- (BOOL)sendAction:(nullable SEL)action to:(nullable id)target;
- (void)sizeToFit;
@end

@interface NSButton : NSControl
@property (nonatomic, copy) NSString *title;
@property (nonatomic, copy) NSString *alternateTitle;
@property (nonatomic, strong, nullable) NSImage *image;
@property (nonatomic, assign) NSBezelStyle bezelStyle;
@property (nonatomic, assign) NSControlStateValue state;
@property (nonatomic, copy) NSString *keyEquivalent;
@property (nonatomic, assign, getter=isBordered) BOOL bordered;
+ (instancetype)buttonWithTitle:(NSString *)title target:(nullable id)target action:(nullable SEL)action;
+ (instancetype)checkboxWithTitle:(NSString *)title target:(nullable id)target action:(nullable SEL)action;
- (void)setButtonType:(NSButtonType)type;
@end

@protocol NSTextFieldDelegate <NSObject>
@optional
- (void)controlTextDidChange:(NSNotification *)obj;
- (void)controlTextDidEndEditing:(NSNotification *)obj;
@end

@interface NSTextField : NSControl
@property (nonatomic, copy, nullable) NSString *placeholderString;
@property (nonatomic, assign, getter=isEditable) BOOL editable;
@property (nonatomic, assign, getter=isSelectable) BOOL selectable;
@property (nonatomic, assign, getter=isBordered) BOOL bordered;
@property (nonatomic, assign, getter=isBezeled) BOOL bezeled;
@property (nonatomic, assign) BOOL drawsBackground;
@property (nonatomic, strong, nullable) NSColor *textColor;
@property (nonatomic, strong, nullable) NSColor *backgroundColor;
@property (nonatomic, weak, nullable) id<NSTextFieldDelegate> delegate;
+ (instancetype)labelWithString:(NSString *)stringValue NS_SWIFT_NAME(init(labelWithString:));
+ (instancetype)wrappingLabelWithString:(NSString *)stringValue;
+ (instancetype)textFieldWithString:(NSString *)stringValue;
@end

@interface NSTextView : NSView
@property (nonatomic, copy) NSString *string;
@property (nonatomic, strong, nullable) NSFont *font;
@property (nonatomic, strong, nullable) NSColor *textColor;
@property (nonatomic, strong, nullable) NSColor *backgroundColor;
@property (nonatomic, assign, getter=isEditable) BOOL editable;
@property (nonatomic, assign, getter=isSelectable) BOOL selectable;
@end

@interface NSSlider : NSControl
@property (nonatomic, assign) double minValue;
@property (nonatomic, assign) double maxValue;
+ (instancetype)sliderWithValue:(double)value minValue:(double)minValue maxValue:(double)maxValue target:(nullable id)target action:(nullable SEL)action;
@end

@interface NSSwitch : NSControl
@property (nonatomic, assign) NSControlStateValue state;
@end

@interface NSProgressIndicator : NSView
@property (nonatomic, assign) double minValue;
@property (nonatomic, assign) double maxValue;
@property (nonatomic, assign) double doubleValue;
@property (nonatomic, assign, getter=isIndeterminate) BOOL indeterminate;
- (void)startAnimation:(nullable id)sender;
- (void)stopAnimation:(nullable id)sender;
@end

@interface NSPopUpButton : NSControl
@property (nonatomic, strong, nullable) NSMenu *menu;
@property (nonatomic, readonly) NSInteger indexOfSelectedItem;
@property (nonatomic, readonly, copy, nullable) NSString *titleOfSelectedItem;
- (void)addItemWithTitle:(NSString *)title;
- (void)addItemsWithTitles:(NSArray<NSString *> *)itemTitles;
- (void)selectItemAtIndex:(NSInteger)index;
@end

@interface NSSegmentedControl : NSControl
@property (nonatomic, assign) NSInteger segmentCount;
@property (nonatomic, assign) NSInteger selectedSegment;
- (void)setLabel:(NSString *)label forSegment:(NSInteger)segment;
@end

@interface NSImageView : NSControl
@property (nonatomic, strong, nullable) NSImage *image;
+ (instancetype)imageViewWithImage:(NSImage *)image;
@end

NS_ASSUME_NONNULL_END
