#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Decodes compiled macOS Interface Builder `.nib` (keyedobjects.nib) archives onto MacBridgeAppKit classes.
@interface NSNib : NSObject

- (nullable instancetype)initWithNibNamed:(NSString *)nibName bundle:(nullable NSBundle *)bundle;
- (nullable instancetype)initWithNibData:(NSData *)nibData bundle:(nullable NSBundle *)bundle;

/// Instantiates archived macOS AppKit objects, wiring outlets/actions and returning top-level objects.
- (BOOL)instantiateWithOwner:(nullable id)owner topLevelObjects:(NSArray * _Nullable * _Nullable)topLevelObjects;

@end

/// Helper invoked by NSApplicationMain to load Info.plist `NSMainNibFile`.
@interface MBNibLoader : NSObject
+ (BOOL)loadMainNibNamed:(NSString *)nibName fromBundle:(NSBundle *)bundle owner:(id)owner;
@end

NS_ASSUME_NONNULL_END
