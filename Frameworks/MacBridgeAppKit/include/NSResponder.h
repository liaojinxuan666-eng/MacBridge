#import <Foundation/Foundation.h>
#import "MBAppKitTypes.h"

NS_ASSUME_NONNULL_BEGIN

@class NSEvent;

@interface NSResponder : NSObject

@property (nonatomic, weak, nullable) NSResponder *nextResponder;

- (BOOL)acceptsFirstResponder;
- (BOOL)becomeFirstResponder;
- (BOOL)resignFirstResponder;
- (BOOL)tryToPerform:(SEL)action with:(nullable id)object;

- (void)mouseDown:(NSEvent *)event;
- (void)mouseUp:(NSEvent *)event;
- (void)keyDown:(NSEvent *)event;
- (void)insertText:(id)insertString;

@end

NS_ASSUME_NONNULL_END
