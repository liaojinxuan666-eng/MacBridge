#import "NSAppearance.h"

@interface NSColor ()
@property (nonatomic, strong, readwrite) UIColor *mb_uiColor;
@end

@implementation NSColor

+ (instancetype)colorWithUIColor:(UIColor *)uiColor {
    NSColor *c = [[NSColor alloc] init];
    c.mb_uiColor = uiColor ?: [UIColor clearColor];
    return c;
}

+ (NSColor *)colorWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha {
    return [self colorWithUIColor:[UIColor colorWithRed:red green:green blue:blue alpha:alpha]];
}

+ (NSColor *)colorWithWhite:(CGFloat)white alpha:(CGFloat)alpha {
    return [self colorWithUIColor:[UIColor colorWithWhite:white alpha:alpha]];
}

+ (NSColor *)clearColor              { return [self colorWithUIColor:[UIColor clearColor]]; }
+ (NSColor *)blackColor              { return [self colorWithUIColor:[UIColor blackColor]]; }
+ (NSColor *)whiteColor              { return [self colorWithUIColor:[UIColor whiteColor]]; }
+ (NSColor *)grayColor               { return [self colorWithUIColor:[UIColor grayColor]]; }
+ (NSColor *)redColor                { return [self colorWithUIColor:[UIColor redColor]]; }
+ (NSColor *)greenColor              { return [self colorWithUIColor:[UIColor greenColor]]; }
+ (NSColor *)blueColor               { return [self colorWithUIColor:[UIColor blueColor]]; }
+ (NSColor *)systemBlueColor         { return [self colorWithUIColor:[UIColor systemBlueColor]]; }
+ (NSColor *)systemGreenColor        { return [self colorWithUIColor:[UIColor systemGreenColor]]; }
+ (NSColor *)systemRedColor          { return [self colorWithUIColor:[UIColor systemRedColor]]; }
+ (NSColor *)systemOrangeColor       { return [self colorWithUIColor:[UIColor systemOrangeColor]]; }
+ (NSColor *)labelColor              { return [self colorWithUIColor:[UIColor labelColor]]; }
+ (NSColor *)secondaryLabelColor     { return [self colorWithUIColor:[UIColor secondaryLabelColor]]; }
+ (NSColor *)windowBackgroundColor   { return [self colorWithUIColor:[UIColor secondarySystemBackgroundColor]]; }
+ (NSColor *)controlBackgroundColor  { return [self colorWithUIColor:[UIColor tertiarySystemBackgroundColor]]; }
+ (NSColor *)textBackgroundColor     { return [self colorWithUIColor:[UIColor systemBackgroundColor]]; }
+ (NSColor *)separatorColor          { return [self colorWithUIColor:[UIColor separatorColor]]; }
+ (NSColor *)controlAccentColor      { return [self colorWithUIColor:[UIColor tintColor]]; }

- (CGColorRef)CGColor { return self.mb_uiColor.CGColor; }
- (void)set           { [self.mb_uiColor set]; }
- (void)setFill       { [self.mb_uiColor setFill]; }
- (void)setStroke     { [self.mb_uiColor setStroke]; }

- (id)copyWithZone:(NSZone *)zone {
    return [NSColor colorWithUIColor:[self.mb_uiColor copyWithZone:zone]];
}

@end

@interface NSFont ()
@property (nonatomic, strong, readwrite) UIFont *mb_uiFont;
@end

@implementation NSFont

+ (instancetype)fontWithUIFont:(UIFont *)uiFont {
    NSFont *f = [[NSFont alloc] init];
    f.mb_uiFont = uiFont ?: [UIFont systemFontOfSize:13.0];
    return f;
}

+ (NSFont *)systemFontOfSize:(CGFloat)fontSize {
    CGFloat sz = (fontSize > 0) ? fontSize : 13.0;
    return [self fontWithUIFont:[UIFont systemFontOfSize:sz]];
}

+ (NSFont *)boldSystemFontOfSize:(CGFloat)fontSize {
    CGFloat sz = (fontSize > 0) ? fontSize : 13.0;
    return [self fontWithUIFont:[UIFont boldSystemFontOfSize:sz]];
}

+ (NSFont *)systemFontOfSize:(CGFloat)fontSize weight:(UIFontWeight)weight {
    CGFloat sz = (fontSize > 0) ? fontSize : 13.0;
    return [self fontWithUIFont:[UIFont systemFontOfSize:sz weight:weight]];
}

+ (NSFont *)monospacedSystemFontOfSize:(CGFloat)fontSize weight:(UIFontWeight)weight {
    CGFloat sz = (fontSize > 0) ? fontSize : 13.0;
    return [self fontWithUIFont:[UIFont monospacedSystemFontOfSize:sz weight:weight]];
}

+ (nullable NSFont *)fontWithName:(NSString *)fontName size:(CGFloat)fontSize {
    CGFloat sz = (fontSize > 0) ? fontSize : 13.0;
    UIFont *uif = [UIFont fontWithName:fontName size:sz];
    return uif ? [self fontWithUIFont:uif] : [self systemFontOfSize:sz];
}

- (CGFloat)pointSize   { return self.mb_uiFont.pointSize; }
- (NSString *)fontName { return self.mb_uiFont.fontName; }

- (id)copyWithZone:(NSZone *)zone {
    (void)zone;
    return [NSFont fontWithUIFont:self.mb_uiFont];
}

@end

@interface NSImage ()
@property (nonatomic, strong, readwrite, nullable) UIImage *mb_uiImage;
@end

@implementation NSImage

+ (nullable instancetype)imageNamed:(NSString *)name {
    UIImage *img = [UIImage imageNamed:name inBundle:[NSBundle mainBundle] compatibleWithTraitCollection:nil];
    if (!img) {
        img = [UIImage systemImageNamed:name];
    }
    return img ? [[NSImage alloc] initWithUIImage:img] : nil;
}

+ (nullable instancetype)imageWithSystemSymbolName:(NSString *)symbolName accessibilityDescription:(nullable NSString *)description {
    (void)description;
    UIImage *img = [UIImage systemImageNamed:symbolName];
    return img ? [[NSImage alloc] initWithUIImage:img] : nil;
}

- (instancetype)initWithSize:(NSSize)size {
    self = [super init];
    if (self) {
        _size = size;
    }
    return self;
}

- (nullable instancetype)initWithContentsOfFile:(NSString *)fileName {
    UIImage *img = [UIImage imageWithContentsOfFile:fileName];
    return img ? [self initWithUIImage:img] : nil;
}

- (nullable instancetype)initWithData:(NSData *)data {
    UIImage *img = [UIImage imageWithData:data];
    return img ? [self initWithUIImage:img] : nil;
}

- (instancetype)initWithUIImage:(UIImage *)uiImage {
    self = [super init];
    if (self) {
        _mb_uiImage = uiImage;
        _size = uiImage.size;
    }
    return self;
}

- (nullable CGImageRef)CGImageForProposedRect:(nullable NSRect *)proposedDestRect context:(nullable id)referenceContext hints:(nullable NSDictionary *)hints {
    (void)proposedDestRect; (void)referenceContext; (void)hints;
    return self.mb_uiImage.CGImage;
}

- (void)drawInRect:(NSRect)rect {
    [self.mb_uiImage drawInRect:rect];
}

- (id)copyWithZone:(NSZone *)zone {
    (void)zone;
    NSImage *copy = [[NSImage alloc] initWithUIImage:self.mb_uiImage];
    copy.size = self.size;
    copy.template = self.template;
    return copy;
}

@end

@interface NSBezierPath ()
@property (nonatomic, strong, readwrite) UIBezierPath *mb_uiPath;
@end

@implementation NSBezierPath

- (instancetype)initWithUIBezierPath:(UIBezierPath *)path {
    self = [super init];
    if (self) {
        _mb_uiPath = path;
    }
    return self;
}

+ (NSBezierPath *)bezierPath {
    return [[NSBezierPath alloc] initWithUIBezierPath:[UIBezierPath bezierPath]];
}

+ (NSBezierPath *)bezierPathWithRect:(NSRect)rect {
    return [[NSBezierPath alloc] initWithUIBezierPath:[UIBezierPath bezierPathWithRect:rect]];
}

+ (NSBezierPath *)bezierPathWithRoundedRect:(NSRect)rect xRadius:(CGFloat)xRadius yRadius:(CGFloat)yRadius {
    (void)yRadius;
    return [[NSBezierPath alloc] initWithUIBezierPath:[UIBezierPath bezierPathWithRoundedRect:rect cornerRadius:xRadius]];
}

+ (NSBezierPath *)bezierPathWithOvalInRect:(NSRect)rect {
    return [[NSBezierPath alloc] initWithUIBezierPath:[UIBezierPath bezierPathWithOvalInRect:rect]];
}

+ (void)fillRect:(NSRect)rect   { UIRectFill(rect); }
+ (void)strokeRect:(NSRect)rect { UIRectFrame(rect); }

- (CGFloat)lineWidth { return self.mb_uiPath.lineWidth; }
- (void)setLineWidth:(CGFloat)lineWidth { self.mb_uiPath.lineWidth = lineWidth; }
- (void)moveToPoint:(NSPoint)point { [self.mb_uiPath moveToPoint:point]; }
- (void)lineToPoint:(NSPoint)point { [self.mb_uiPath addLineToPoint:point]; }
- (void)closePath { [self.mb_uiPath closePath]; }
- (void)fill      { [self.mb_uiPath fill]; }
- (void)stroke    { [self.mb_uiPath stroke]; }

- (id)copyWithZone:(NSZone *)zone {
    return [[NSBezierPath alloc] initWithUIBezierPath:[self.mb_uiPath copyWithZone:zone]];
}

@end

@implementation NSGraphicsContext

+ (nullable NSGraphicsContext *)currentContext {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    if (!ctx) return nil;
    NSGraphicsContext *gc = [[NSGraphicsContext alloc] init];
    return gc;
}

- (CGContextRef)CGContext {
    return UIGraphicsGetCurrentContext();
}

+ (void)saveGraphicsState {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    if (ctx) CGContextSaveGState(ctx);
}

+ (void)restoreGraphicsState {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    if (ctx) CGContextRestoreGState(ctx);
}

@end

@implementation NSScreen

+ (nullable NSScreen *)mainScreen {
    static NSScreen *screen = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        screen = [[NSScreen alloc] init];
    });
    return screen;
}

+ (NSArray<NSScreen *> *)screens {
    return @[ [self mainScreen] ];
}

- (NSRect)frame {
    return [UIScreen mainScreen].bounds;
}

- (NSRect)visibleFrame {
    CGRect b = [UIScreen mainScreen].bounds;
    /* Reserve 28pt top menu bar and 64pt bottom dock on desktop canvas */
    return CGRectMake(b.origin.x, b.origin.y + 64.0, b.size.width, MAX(100.0, b.size.height - 92.0));
}

- (CGFloat)backingScaleFactor {
    return [UIScreen mainScreen].scale;
}

@end

@implementation NSEvent
@end
