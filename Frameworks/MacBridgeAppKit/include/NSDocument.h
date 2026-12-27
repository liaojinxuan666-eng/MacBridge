#import <Foundation/Foundation.h>
#import "NSWindow.h"

NS_ASSUME_NONNULL_BEGIN

@interface NSDocument : NSObject
@property (nonatomic, copy, nullable) NSURL *fileURL;
@property (nonatomic, copy, nullable) NSString *fileType;
@property (nonatomic, copy) NSString *displayName;
@property (nonatomic, readonly) NSArray<NSWindowController *> *windowControllers;
@property (nonatomic, readonly, getter=isDocumentEdited) BOOL documentEdited;

- (nullable instancetype)initWithContentsOfURL:(NSURL *)url ofType:(NSString *)typeName error:(NSError * _Nullable * _Nullable)outError;
- (void)makeWindowControllers;
- (void)addWindowController:(NSWindowController *)windowController;
- (void)showWindows;
- (nullable NSData *)dataOfType:(NSString *)typeName error:(NSError * _Nullable * _Nullable)outError;
- (BOOL)readFromData:(NSData *)data ofType:(NSString *)typeName error:(NSError * _Nullable * _Nullable)outError;
- (BOOL)writeToURL:(NSURL *)url ofType:(NSString *)typeName error:(NSError * _Nullable * _Nullable)outError;
- (void)saveDocument:(nullable id)sender;
@end

@interface NSDocumentController : NSObject
@property (class, strong, readonly) NSDocumentController *sharedDocumentController;
@property (nonatomic, readonly) NSArray<NSDocument *> *documents;
@property (nonatomic, readonly, nullable) NSDocument *currentDocument;
- (void)addDocument:(NSDocument *)document;
- (void)removeDocument:(NSDocument *)document;
- (void)newDocument:(nullable id)sender;
- (void)openDocument:(nullable id)sender;
- (void)openDocumentWithContentsOfURL:(NSURL *)url
                              display:(BOOL)displayDocument
                    completionHandler:(void (^)(NSDocument * _Nullable document, BOOL documentWasAlreadyOpen, NSError * _Nullable error))completionHandler;
@end

NS_ASSUME_NONNULL_END
