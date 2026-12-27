import SwiftUI

@main
struct MacBridgeHostApp: App {
    init() {
        try? MBVirtualFS.sharedFS().bootstrapFilesystem()
        MBGuestLoader.sharedLoader().installRuntimeHooksIfNeeded()
    }

    var body: some Scene {
        WindowGroup {
            DesktopShellView()
        }
    }
}
