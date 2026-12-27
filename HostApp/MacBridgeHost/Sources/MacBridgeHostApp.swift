import SwiftUI

@main
struct MacBridgeHostApp: App {
    init() {
        try? MBVirtualFS.shared().bootstrapFilesystem()
        MBGuestLoader.shared().installRuntimeHooksIfNeeded()
    }

    var body: some Scene {
        WindowGroup {
            DesktopShellView()
        }
    }
}
