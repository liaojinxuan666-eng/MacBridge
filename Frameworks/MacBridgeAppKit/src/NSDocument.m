#import "NSDocument.h"
#import "NSSystemUI.h"

@interface NSDocument ()
@property (nonatomic, strong) NSMutableArray<NSWindowController *> *wcStorage;
@property (nonatomic, assign, readwrite, getter=isDocumentEdited) BOOL documentEdited;
@end

@implementation NSDocument

- (instancetype)init {
    self = [super init];
    if (self) {
        _wcStorage = [NSMutableArray array];
        _displayName = @"Untitled";
    }
    return self;
}

- (nullable instancetype)initWithContentsOfURL:(NSURL *)url ofType:(NSString *)typeName error:(NSError * _Nullable * _Nullable)outError {
    self = [self init];
    if (self) {
        _fileURL = [url copy];
        _fileType = [typeName copy];
        _displayName = url.lastPathComponent ?: @"Untitled";
        NSData *data = [NSData dataWithContentsOfURL:url options:0 error:outError];
        if (!data) return nil;
        if (![self readFromData:data ofType:typeName error:outError]) {
            return nil;
        }
    }
    return self;
}

- (NSArray<NSWindowController *> *)windowControllers {
    return [self.wcStorage copy];
}

- (void)makeWindowControllers {}

- (void)addWindowController:(NSWindowController *)windowController {
    if (windowController && ![self.wcStorage containsObject:windowController]) {
        [self.wcStorage addObject:windowController];
    }
}

- (void)showWindows {
    for (NSWindowController *wc in self.wcStorage) {
        [wc showWindow:self];
    }
}

- (nullable NSData *)dataOfType:(NSString *)typeName error:(NSError * _Nullable * _Nullable)outError {
    (void)typeName; (void)outError;
    return [NSData data];
}

- (BOOL)readFromData:(NSData *)data ofType:(NSString *)typeName error:(NSError * _Nullable * _Nullable)outError {
    (void)data; (void)typeName; (void)outError;
    return YES;
}

- (BOOL)writeToURL:(NSURL *)url ofType:(NSString *)typeName error:(NSError * _Nullable * _Nullable)outError {
    NSData *data = [self dataOfType:typeName error:outError];
    if (!data) return NO;
    return [data writeToURL:url options:NSDataWritingAtomic error:outError];
}

- (void)saveDocument:(nullable id)sender {
    (void)sender;
    if (self.fileURL) {
        [self writeToURL:self.fileURL ofType:self.fileType ?: @"public.data" error:nil];
        self.documentEdited = NO;
        return;
    }
    NSSavePanel *panel = [NSSavePanel savePanel];
    panel.nameFieldStringValue = self.displayName ?: @"Untitled.txt";
    [panel beginWithCompletionHandler:^(NSModalResponse result) {
        if (result == NSModalResponseOK && panel.URL) {
            self.fileURL = panel.URL;
            self.displayName = panel.URL.lastPathComponent ?: @"Untitled";
            [self writeToURL:panel.URL ofType:self.fileType ?: @"public.data" error:nil];
            self.documentEdited = NO;
        }
    }];
}

@end

@interface NSDocumentController ()
@property (nonatomic, strong) NSMutableArray<NSDocument *> *docsStorage;
@end

@implementation NSDocumentController

+ (NSDocumentController *)sharedDocumentController {
    static NSDocumentController *ctrl = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        ctrl = [[NSDocumentController alloc] init];
    });
    return ctrl;
}

- (instancetype)init {
    self = [super init];
    if (self) {
        _docsStorage = [NSMutableArray array];
    }
    return self;
}

- (NSArray<NSDocument *> *)documents { return [self.docsStorage copy]; }
- (nullable NSDocument *)currentDocument { return self.docsStorage.lastObject; }

- (void)addDocument:(NSDocument *)document {
    if (document && ![self.docsStorage containsObject:document]) {
        [self.docsStorage addObject:document];
    }
}

- (void)removeDocument:(NSDocument *)document {
    [self.docsStorage removeObject:document];
}

- (void)newDocument:(nullable id)sender {
    (void)sender;
    NSDocument *doc = [[NSDocument alloc] init];
    [self addDocument:doc];
    [doc makeWindowControllers];
    [doc showWindows];
}

- (void)openDocument:(nullable id)sender {
    (void)sender;
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    [panel beginWithCompletionHandler:^(NSModalResponse result) {
        if (result == NSModalResponseOK && panel.URL) {
            [self openDocumentWithContentsOfURL:panel.URL display:YES completionHandler:^(NSDocument *doc, BOOL alreadyOpen, NSError *err) {
                (void)doc; (void)alreadyOpen; (void)err;
            }];
        }
    }];
}

- (void)openDocumentWithContentsOfURL:(NSURL *)url
                              display:(BOOL)displayDocument
                    completionHandler:(void (^)(NSDocument * _Nullable, BOOL, NSError * _Nullable))completionHandler {
    for (NSDocument *existing in self.docsStorage) {
        if ([existing.fileURL isEqual:url]) {
            if (displayDocument) [existing showWindows];
            if (completionHandler) completionHandler(existing, YES, nil);
            return;
        }
    }
    NSError *err = nil;
    NSDocument *doc = [[NSDocument alloc] initWithContentsOfURL:url ofType:url.pathExtension ?: @"public.data" error:&err];
    if (!doc) {
        if (completionHandler) completionHandler(nil, NO, err);
        return;
    }
    [self addDocument:doc];
    [doc makeWindowControllers];
    if (displayDocument) [doc showWindows];
    if (completionHandler) completionHandler(doc, NO, nil);
}

@end
