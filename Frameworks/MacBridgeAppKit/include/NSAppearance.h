#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import "MBAppKitTypes.h"

NS_ASSUME_NONNULL_BEGIN

@interface NSColor : NSObject <NSCopying>
@property (nonatomic, strong, readonly) UIColor *mb_uiColor;
+ (instancetype)colorWithUIColor:(UIColor *)uiColor;
+ (NSColor *)colorWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha;
+ (NSColor *)colorWithWhite:(CGFloat)white alpha:(CGFloat)alpha;
+ (NSColor *)clearColor;
+ (NSColor *)blackColor;
+ (NSColor *)whiteColor;
+ (NSColor *)grayColor;
+ (NSColor *)redColor;
+ (NSColor *)greenColor;
+ (NSColor *)blueColor;
+ (NSColor *)systemBlueColor;
+ (NSColor *)systemGreenColor;
+ (NSColor *)systemRedColor;
+ (NSColor *)systemOrangeColor;
+ (NSColor *)labelColor;
+ (NSColor *)secondaryLabelColor;
+ (NSColor *)windowBackgroundColor;
+ (NSColor *)controlBackgroundColor;
+ (NSColor *)textBackgroundColor;
+ (NSColor *)separatorColor;
+ (NSColor *)controlAccentColor;
- (CGColorRef)CGColor;
- (void)set;
- (void)setFill;
- (void)setStroke;
@end

@interface NSFont : NSObject <NSCopying>
@property (nonatomic, strong, readonly) UIFont *mb_uiFont;
@property (nonatomic, readonly) CGFloat pointSize;
@property (nonatomic, readonly, copy) NSString *fontName;
+ (instancetype)fontWithUIFont:(UIFont *)uiFont;
+ (NSFont *)systemFontOfSize:(CGFloat)fontSize;
+ (NSFont *)boldSystemFontOfSize:(CGFloat)fontSize;
+ (NSFont *)systemFontOfSize:(CGFloat)fontSize weight:(UIFontWeight)weight;
+ (NSFont *)monospacedSystemFontOfSize:(CGFloat)fontSize weight:(UIFontWeight)weight;
+ (nullable NSFont *)fontWithName:(NSString *)fontName size:(CGFloat)fontSize;
@end

@interface NSImage : NSObject <NSCopying>
@property (nonatomic, strong, readonly, nullable) UIImage *mb_uiImage;
@property (nonatomic, assign) NSSize size;
@property (nonatomic, getter=isTemplate) BOOL template;
+ (nullable instancetype)imageNamed:(NSString *)name;
+ (nullable instancetype)imageWithSystemSymbolName:(NSString *)symbolName accessibilityDescription:(nullable NSString *)description;
- (instancetype)initWithSize:(NSSize)size;
- (nullable instancetype)initWithContentsOfFile:(NSString *)fileName;
- (nullable instancetype)initWithData:(NSData *)data;
- (instancetype)initWithUIImage:(UIImage *)uiImage;
- (nullable CGImageRef)CGImageForProposedRect:(nullable NSRect *)proposedDestRect context:(nullable id)referenceContext hints:(nullable NSDictionary *)hints;
- (void)drawInRect:(NSRect)rect;
@end

@interface NSBezierPath : NSObject <NSCopying>
@property (nonatomic, strong, readonly) UIBezierPath *mb_uiPath;
@property (nonatomic, assign) CGFloat lineWidth;
+ (NSBezierPath *)bezierPath;
+ (NSBezierPath *)bezierPathWithRect:(NSRect)rect;
+ (NSBezierPath *)bezierPathWithRoundedRect:(NSRect)rect xRadius:(CGFloat)xRadius yRadius:(CGFloat)yRadius;
+ (NSBezierPath *)bezierPathWithOvalInRect:(NSRect)rect;
+ (void)fillRect:(NSRect)rect;
+ (void)strokeRect:(NSRect)rect;
- (void)moveToPoint:(NSPoint)point;
- (void)lineToPoint:(NSPoint)point;
- (void)closePath;
- (void)fill;
- (void)stroke;
@end

@interface NSGraphicsContext : NSObject
@property (nonatomic, readonly) CGContextRef CGContext;
+ (nullable NSGraphicsContext *)currentContext;
+ (void)saveGraphicsState;
+ (void)restoreGraphicsState;
@end

@interface NSScreen : NSObject
@property (nonatomic, readonly) NSRect frame;
@property (nonatomic, readonly) NSRect visibleFrame;
@property (nonatomic, readonly) CGFloat backingScaleFactor;
+ (nullable NSScreen *)mainScreen;
+ (NSArray<NSScreen *> *)screens;
@end

@interface NSEvent : NSObject
@property (nonatomic, assign) NSPoint locationInWindow;
@property (nonatomic, assign) NSEventModifierFlags modifierFlags;
@property (nonatomic, copy, nullable) NSString *characters;
@property (nonatomic, copy, nullable) NSString *charactersIgnoringModifiers;
@property (nonatomic, assign) unsigned short keyCode;
@property (nonatomic, assign) NSInteger clickCount;
@end

NS_ASSUME_NONNULL_END
