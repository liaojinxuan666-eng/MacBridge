#import "NSControl.h"
#import "NSApplication.h"

@implementation NSControl

- (instancetype)initWithFrame:(NSRect)frameRect {
    self = [super initWithFrame:frameRect];
    if (self) {
        _enabled = YES;
        _stringValue = @"";
    }
    return self;
}

- (BOOL)sendAction:(nullable SEL)action to:(nullable id)target {
    SEL act = action ?: self.action;
    if (!act) return NO;
    return [[NSApplication sharedApplication] sendAction:act to:(target ?: self.target) from:self];
}

- (void)sizeToFit {
    [self.mb_uiView sizeToFit];
    CGRect f = self.frame;
    f.size = self.mb_uiView.bounds.size;
    self.frame = f;
}

- (NSInteger)integerValue { return self.stringValue.integerValue; }
- (void)setIntegerValue:(NSInteger)v { self.stringValue = [NSString stringWithFormat:@"%ld", (long)v]; }
- (int)intValue { return self.stringValue.intValue; }
- (void)setIntValue:(int)v { self.stringValue = [NSString stringWithFormat:@"%d", v]; }
- (double)doubleValue { return self.stringValue.doubleValue; }
- (void)setDoubleValue:(double)v { self.stringValue = [NSString stringWithFormat:@"%g", v]; }
- (float)floatValue { return self.stringValue.floatValue; }
- (void)setFloatValue:(float)v { self.stringValue = [NSString stringWithFormat:@"%g", v]; }

@end

/* ---------- NSButton ---------- */

@interface NSButton ()
@property (nonatomic, strong) UIButton *uiButton;
@property (nonatomic, assign) NSButtonType buttonTypeStorage;
@end

@implementation NSButton

- (instancetype)initWithFrame:(NSRect)frameRect {
    UIButton *btn = [UIButton buttonWithType:UIButtonTypeSystem];
    btn.frame = frameRect;
    btn.layer.cornerRadius = 7.0;
    btn.backgroundColor = [UIColor tertiarySystemFillColor];
    btn.titleLabel.font = [UIFont systemFontOfSize:14.0 weight:UIFontWeightMedium];
    [btn setTitleColor:[UIColor labelColor] forState:UIControlStateNormal];
    self = [super mb_initWithUIView:btn frame:frameRect];
    if (self) {
        _uiButton = btn;
        _bordered = YES;
        _bezelStyle = NSBezelStyleRounded;
        self.enabled = YES;
        [btn addTarget:self action:@selector(mb_handleTap) forControlEvents:UIControlEventTouchUpInside];
    }
    return self;
}

+ (instancetype)buttonWithTitle:(NSString *)title target:(nullable id)target action:(nullable SEL)action {
    NSButton *b = [[NSButton alloc] initWithFrame:NSMakeRect(0, 0, 100, 34)];
    b.title = title;
    b.target = target;
    b.action = action;
    return b;
}

+ (instancetype)checkboxWithTitle:(NSString *)title target:(nullable id)target action:(nullable SEL)action {
    NSButton *b = [self buttonWithTitle:title target:target action:action];
    [b setButtonType:NSButtonTypeSwitch];
    return b;
}

- (void)setButtonType:(NSButtonType)type {
    self.buttonTypeStorage = type;
    if (type == NSButtonTypeSwitch || type == NSButtonTypeRadio) {
        self.uiButton.backgroundColor = [UIColor clearColor];
        [self mb_refreshToggleIcon];
    }
}

- (void)mb_refreshToggleIcon {
    if (self.buttonTypeStorage == NSButtonTypeSwitch) {
        NSString *sym = (self.state == NSControlStateValueOn) ? @"checkmark.square.fill" : @"square";
        [self.uiButton setImage:[UIImage systemImageNamed:sym] forState:UIControlStateNormal];
    } else if (self.buttonTypeStorage == NSButtonTypeRadio) {
        NSString *sym = (self.state == NSControlStateValueOn) ? @"largecircle.fill.circle" : @"circle";
        [self.uiButton setImage:[UIImage systemImageNamed:sym] forState:UIControlStateNormal];
    }
}

- (void)mb_handleTap {
    if (self.buttonTypeStorage == NSButtonTypeSwitch || self.buttonTypeStorage == NSButtonTypeToggle) {
        self.state = (self.state == NSControlStateValueOn) ? NSControlStateValueOff : NSControlStateValueOn;
        [self mb_refreshToggleIcon];
    }
    [self sendAction:self.action to:self.target];
}

- (NSString *)title { return [self.uiButton titleForState:UIControlStateNormal] ?: @""; }
- (void)setTitle:(NSString *)title {
    [self.uiButton setTitle:title forState:UIControlStateNormal];
}

- (void)setImage:(NSImage *)image {
    _image = image;
    [self.uiButton setImage:image.mb_uiImage forState:UIControlStateNormal];
}

- (void)setFont:(NSFont *)font {
    [super setFont:font];
    if (font) self.uiButton.titleLabel.font = font.mb_uiFont;
}

- (void)setEnabled:(BOOL)enabled {
    [super setEnabled:enabled];
    self.uiButton.enabled = enabled;
    self.uiButton.alpha = enabled ? 1.0 : 0.45;
}

- (void)setBordered:(BOOL)bordered {
    _bordered = bordered;
    self.uiButton.backgroundColor = bordered ? [UIColor tertiarySystemFillColor] : [UIColor clearColor];
}

- (void)setKeyEquivalent:(NSString *)keyEquivalent {
    _keyEquivalent = [keyEquivalent copy] ?: @"";
    if ([_keyEquivalent isEqualToString:@"\r"]) {
        self.uiButton.backgroundColor = [UIColor systemBlueColor];
        [self.uiButton setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    }
}

@end

/* ---------- NSTextField ---------- */

@interface NSTextField () <UITextFieldDelegate>
@property (nonatomic, strong) UITextField *uiTextField;
@end

@implementation NSTextField

- (instancetype)initWithFrame:(NSRect)frameRect {
    UITextField *tf = [[UITextField alloc] initWithFrame:frameRect];
    tf.borderStyle = UITextBorderStyleRoundedRect;
    tf.font = [UIFont systemFontOfSize:14.0];
    tf.textColor = [UIColor labelColor];
    self = [super mb_initWithUIView:tf frame:frameRect];
    if (self) {
        _uiTextField = tf;
        _editable = YES;
        _selectable = YES;
        _bordered = YES;
        _bezeled = YES;
        _drawsBackground = YES;
        tf.delegate = self;
        [tf addTarget:self action:@selector(mb_textChanged) forControlEvents:UIControlEventEditingChanged];
    }
    return self;
}

+ (instancetype)labelWithString:(NSString *)stringValue {
    NSTextField *tf = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 200, 24)];
    tf.stringValue = stringValue;
    tf.editable = NO;
    tf.bordered = NO;
    tf.bezeled = NO;
    tf.drawsBackground = NO;
    return tf;
}

+ (instancetype)wrappingLabelWithString:(NSString *)stringValue {
    return [self labelWithString:stringValue];
}

+ (instancetype)textFieldWithString:(NSString *)stringValue {
    NSTextField *tf = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 200, 30)];
    tf.stringValue = stringValue;
    return tf;
}

- (NSString *)stringValue { return self.uiTextField.text ?: @""; }
- (void)setStringValue:(NSString *)stringValue {
    self.uiTextField.text = stringValue;
}

- (NSString *)placeholderString { return self.uiTextField.placeholder; }
- (void)setPlaceholderString:(NSString *)placeholderString { self.uiTextField.placeholder = placeholderString; }

- (void)setEditable:(BOOL)editable {
    _editable = editable;
    self.uiTextField.userInteractionEnabled = editable;
}

- (void)setBordered:(BOOL)bordered {
    _bordered = bordered;
    self.uiTextField.borderStyle = bordered ? UITextBorderStyleRoundedRect : UITextBorderStyleNone;
}

- (void)setBezeled:(BOOL)bezeled {
    _bezeled = bezeled;
    self.uiTextField.borderStyle = bezeled ? UITextBorderStyleRoundedRect : UITextBorderStyleNone;
}

- (void)setDrawsBackground:(BOOL)drawsBackground {
    _drawsBackground = drawsBackground;
    self.uiTextField.backgroundColor = drawsBackground ? [UIColor systemBackgroundColor] : [UIColor clearColor];
}

- (void)setFont:(NSFont *)font {
    [super setFont:font];
    if (font) self.uiTextField.font = font.mb_uiFont;
}

- (void)setAlignment:(NSTextAlignment)alignment {
    [super setAlignment:alignment];
    self.uiTextField.textAlignment = alignment;
}

- (void)setTextColor:(NSColor *)textColor {
    _textColor = textColor;
    self.uiTextField.textColor = textColor.mb_uiColor;
}

- (void)setBackgroundColor:(NSColor *)backgroundColor {
    _backgroundColor = backgroundColor;
    self.uiTextField.backgroundColor = backgroundColor.mb_uiColor;
}

- (void)mb_textChanged {
    if ([self.delegate respondsToSelector:@selector(controlTextDidChange:)]) {
        NSNotification *n = [NSNotification notificationWithName:@"NSControlTextDidChangeNotification" object:self];
        [self.delegate controlTextDidChange:n];
    }
}

- (BOOL)textFieldShouldReturn:(UITextField *)textField {
    [textField resignFirstResponder];
    [self sendAction:self.action to:self.target];
    if ([self.delegate respondsToSelector:@selector(controlTextDidEndEditing:)]) {
        NSNotification *n = [NSNotification notificationWithName:@"NSControlTextDidEndEditingNotification" object:self];
        [self.delegate controlTextDidEndEditing:n];
    }
    return YES;
}

@end

/* ---------- NSTextView ---------- */

@interface NSTextView ()
@property (nonatomic, strong) UITextView *uiTextView;
@end

@implementation NSTextView

- (instancetype)initWithFrame:(NSRect)frameRect {
    UITextView *tv = [[UITextView alloc] initWithFrame:frameRect];
    tv.font = [UIFont monospacedSystemFontOfSize:13.0 weight:UIFontWeightRegular];
    tv.textColor = [UIColor labelColor];
    tv.backgroundColor = [UIColor systemBackgroundColor];
    self = [super mb_initWithUIView:tv frame:frameRect];
    if (self) {
        _uiTextView = tv;
    }
    return self;
}

- (NSString *)string { return self.uiTextView.text ?: @""; }
- (void)setString:(NSString *)string { self.uiTextView.text = string; }
- (void)setFont:(NSFont *)font { _font = font; self.uiTextView.font = font.mb_uiFont; }
- (void)setTextColor:(NSColor *)textColor { _textColor = textColor; self.uiTextView.textColor = textColor.mb_uiColor; }
- (void)setBackgroundColor:(NSColor *)backgroundColor { _backgroundColor = backgroundColor; self.uiTextView.backgroundColor = backgroundColor.mb_uiColor; }
- (BOOL)isEditable { return self.uiTextView.editable; }
- (void)setEditable:(BOOL)editable { self.uiTextView.editable = editable; }
- (BOOL)isSelectable { return self.uiTextView.selectable; }
- (void)setSelectable:(BOOL)selectable { self.uiTextView.selectable = selectable; }

@end

/* ---------- NSSlider ---------- */

@interface NSSlider ()
@property (nonatomic, strong) UISlider *uiSlider;
@end

@implementation NSSlider

- (instancetype)initWithFrame:(NSRect)frameRect {
    UISlider *sl = [[UISlider alloc] initWithFrame:frameRect];
    self = [super mb_initWithUIView:sl frame:frameRect];
    if (self) {
        _uiSlider = sl;
        sl.minimumValue = 0.0f;
        sl.maximumValue = 100.0f;
        [sl addTarget:self action:@selector(mb_valueChanged) forControlEvents:UIControlEventValueChanged];
    }
    return self;
}

+ (instancetype)sliderWithValue:(double)value minValue:(double)minValue maxValue:(double)maxValue target:(nullable id)target action:(nullable SEL)action {
    NSSlider *s = [[NSSlider alloc] initWithFrame:NSMakeRect(0, 0, 160, 28)];
    s.minValue = minValue;
    s.maxValue = maxValue;
    s.doubleValue = value;
    s.target = target;
    s.action = action;
    return s;
}

- (void)mb_valueChanged { [self sendAction:self.action to:self.target]; }
- (double)minValue { return self.uiSlider.minimumValue; }
- (void)setMinValue:(double)v { self.uiSlider.minimumValue = (float)v; }
- (double)maxValue { return self.uiSlider.maximumValue; }
- (void)setMaxValue:(double)v { self.uiSlider.maximumValue = (float)v; }
- (double)doubleValue { return self.uiSlider.value; }
- (void)setDoubleValue:(double)v { self.uiSlider.value = (float)v; }
- (float)floatValue { return self.uiSlider.value; }
- (void)setFloatValue:(float)v { self.uiSlider.value = v; }

@end

/* ---------- NSSwitch ---------- */

@interface NSSwitch ()
@property (nonatomic, strong) UISwitch *uiSwitch;
@end

@implementation NSSwitch

- (instancetype)initWithFrame:(NSRect)frameRect {
    UISwitch *sw = [[UISwitch alloc] initWithFrame:frameRect];
    self = [super mb_initWithUIView:sw frame:frameRect];
    if (self) {
        _uiSwitch = sw;
        [sw addTarget:self action:@selector(mb_toggled) forControlEvents:UIControlEventValueChanged];
    }
    return self;
}

- (void)mb_toggled { [self sendAction:self.action to:self.target]; }
- (NSControlStateValue)state { return self.uiSwitch.isOn ? NSControlStateValueOn : NSControlStateValueOff; }
- (void)setState:(NSControlStateValue)state { self.uiSwitch.on = (state == NSControlStateValueOn); }

@end

/* ---------- NSProgressIndicator ---------- */

@interface NSProgressIndicator ()
@property (nonatomic, strong) UIProgressView *uiProgress;
@property (nonatomic, strong) UIActivityIndicatorView *uiSpinner;
@end

@implementation NSProgressIndicator

- (instancetype)initWithFrame:(NSRect)frameRect {
    UIView *box = [[UIView alloc] initWithFrame:frameRect];
    self = [super mb_initWithUIView:box frame:frameRect];
    if (self) {
        _minValue = 0.0;
        _maxValue = 100.0;
        _uiProgress = [[UIProgressView alloc] initWithProgressViewStyle:UIProgressViewStyleDefault];
        _uiProgress.frame = CGRectMake(0, frameRect.size.height / 2.0 - 2.0, frameRect.size.width, 4.0);
        _uiProgress.autoresizingMask = UIViewAutoresizingFlexibleWidth;
        [box addSubview:_uiProgress];

        _uiSpinner = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
        _uiSpinner.center = CGPointMake(frameRect.size.width / 2.0, frameRect.size.height / 2.0);
        _uiSpinner.hidden = YES;
        [box addSubview:_uiSpinner];
    }
    return self;
}

- (void)setDoubleValue:(double)doubleValue {
    _doubleValue = doubleValue;
    double span = MAX(0.0001, self.maxValue - self.minValue);
    self.uiProgress.progress = (float)MIN(1.0, MAX(0.0, (doubleValue - self.minValue) / span));
}

- (void)setIndeterminate:(BOOL)indeterminate {
    _indeterminate = indeterminate;
    self.uiProgress.hidden = indeterminate;
    self.uiSpinner.hidden = !indeterminate;
}

- (void)startAnimation:(nullable id)sender { (void)sender; [self.uiSpinner startAnimating]; }
- (void)stopAnimation:(nullable id)sender  { (void)sender; [self.uiSpinner stopAnimating]; }

@end

/* ---------- NSPopUpButton ---------- */

@interface NSPopUpButton ()
@property (nonatomic, strong) UIButton *uiPopup;
@property (nonatomic, assign, readwrite) NSInteger indexOfSelectedItem;
@end

@implementation NSPopUpButton

- (instancetype)initWithFrame:(NSRect)frameRect {
    UIButton *btn = [UIButton buttonWithType:UIButtonTypeSystem];
    btn.frame = frameRect;
    btn.layer.cornerRadius = 7.0;
    btn.backgroundColor = [UIColor tertiarySystemFillColor];
    btn.showsMenuAsPrimaryAction = YES;
    self = [super mb_initWithUIView:btn frame:frameRect];
    if (self) {
        _uiPopup = btn;
        _menu = [[NSMenu alloc] initWithTitle:@""];
        _indexOfSelectedItem = -1;
    }
    return self;
}

- (void)mb_rebuildMenu {
    NSMutableArray<UIAction *> *actions = [NSMutableArray array];
    NSArray<NSMenuItem *> *items = self.menu.itemArray;
    for (NSUInteger i = 0; i < items.count; ++i) {
        NSMenuItem *item = items[i];
        __weak NSPopUpButton *weakSelf = self;
        UIAction *a = [UIAction actionWithTitle:item.title image:nil identifier:nil handler:^(__kindof UIAction * _Nonnull action) {
            (void)action;
            [weakSelf selectItemAtIndex:(NSInteger)i];
            [weakSelf sendAction:weakSelf.action to:weakSelf.target];
        }];
        if ((NSInteger)i == self.indexOfSelectedItem) a.state = UIMenuElementStateOn;
        [actions addObject:a];
    }
    self.uiPopup.menu = [UIMenu menuWithTitle:@"" children:actions];
}

- (void)addItemWithTitle:(NSString *)title {
    [self.menu addItemWithTitle:title action:nil keyEquivalent:@""];
    if (self.indexOfSelectedItem < 0) [self selectItemAtIndex:0];
    else [self mb_rebuildMenu];
}

- (void)addItemsWithTitles:(NSArray<NSString *> *)itemTitles {
    for (NSString *t in itemTitles) [self addItemWithTitle:t];
}

- (void)selectItemAtIndex:(NSInteger)index {
    if (index < 0 || index >= self.menu.numberOfItems) return;
    self.indexOfSelectedItem = index;
    NSString *title = [self.menu itemAtIndex:index].title;
    [self.uiPopup setTitle:title forState:UIControlStateNormal];
    [self mb_rebuildMenu];
}

- (nullable NSString *)titleOfSelectedItem {
    return [self.menu itemAtIndex:self.indexOfSelectedItem].title;
}

@end

/* ---------- NSSegmentedControl ---------- */

@interface NSSegmentedControl ()
@property (nonatomic, strong) UISegmentedControl *uiSeg;
@end

@implementation NSSegmentedControl

- (instancetype)initWithFrame:(NSRect)frameRect {
    UISegmentedControl *sc = [[UISegmentedControl alloc] initWithFrame:frameRect];
    self = [super mb_initWithUIView:sc frame:frameRect];
    if (self) {
        _uiSeg = sc;
        [sc addTarget:self action:@selector(mb_segChanged) forControlEvents:UIControlEventValueChanged];
    }
    return self;
}

- (void)mb_segChanged { [self sendAction:self.action to:self.target]; }
- (NSInteger)segmentCount { return (NSInteger)self.uiSeg.numberOfSegments; }
- (void)setSegmentCount:(NSInteger)count {
    [self.uiSeg removeAllSegments];
    for (NSInteger i = 0; i < count; ++i) {
        [self.uiSeg insertSegmentWithTitle:@"" atIndex:(NSUInteger)i animated:NO];
    }
}
- (NSInteger)selectedSegment { return self.uiSeg.selectedSegmentIndex; }
- (void)setSelectedSegment:(NSInteger)idx { self.uiSeg.selectedSegmentIndex = idx; }
- (void)setLabel:(NSString *)label forSegment:(NSInteger)segment {
    if (segment >= 0 && (NSUInteger)segment < self.uiSeg.numberOfSegments) {
        [self.uiSeg setTitle:label forSegmentAtIndex:(NSUInteger)segment];
    }
}

@end

/* ---------- NSImageView ---------- */

@interface NSImageView ()
@property (nonatomic, strong) UIImageView *uiImageView;
@end

@implementation NSImageView

- (instancetype)initWithFrame:(NSRect)frameRect {
    UIImageView *iv = [[UIImageView alloc] initWithFrame:frameRect];
    iv.contentMode = UIViewContentModeScaleAspectFit;
    self = [super mb_initWithUIView:iv frame:frameRect];
    if (self) {
        _uiImageView = iv;
    }
    return self;
}

+ (instancetype)imageViewWithImage:(NSImage *)image {
    NSImageView *iv = [[NSImageView alloc] initWithFrame:NSMakeRect(0, 0, image.size.width, image.size.height)];
    iv.image = image;
    return iv;
}

- (void)setImage:(NSImage *)image {
    _image = image;
    self.uiImageView.image = image.mb_uiImage;
}

@end
