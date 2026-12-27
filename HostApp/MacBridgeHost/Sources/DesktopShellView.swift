import SwiftUI
import UniformTypeIdentifiers

/// Bridges MBWindowManager's UIKit floating window canvas directly into the SwiftUI Desktop.
private struct DesktopCanvasRepresentable: UIViewControllerRepresentable {
    func makeUIViewController(context: Context) -> UIViewController {
        let vc = UIViewController()
        vc.view.backgroundColor = .clear
        MBWindowManager.sharedManager().desktopCanvasView = vc.view
        MBWindowManager.sharedManager().presentingViewController = vc
        return vc
    }

    func updateUIViewController(_ uiViewController: UIViewController, context: Context) {
        MBWindowManager.sharedManager().desktopCanvasView = uiViewController.view
        MBWindowManager.sharedManager().presentingViewController = uiViewController
    }
}

private final class MenuBarObserver: NSObject, ObservableObject, MBWindowManagerObserver {
    @Published var activeWindowTitle: String = "Desktop"
    @Published var windowCount: Int = 0
    @Published var menuTitles: [String] = []
    @Published var activeMenu: NSMenu?

    override init() {
        super.init()
        MBWindowManager.sharedManager().observer = self
    }

    func windowManagerDidUpdateWindows(_ windows: [NSWindow], activeWindow: NSWindow?) {
        self.windowCount = windows.count
        self.activeWindowTitle = activeWindow?.title ?? "Desktop"
    }

    func windowManagerDidUpdateMainMenu(_ mainMenu: NSMenu?) {
        self.activeMenu = mainMenu
        self.menuTitles = mainMenu?.itemArray.map { $0.title } ?? []
    }
}

struct DesktopShellView: View {
    @ObservedObject var store = AppStoreManager.shared
    @ObservedObject var signer = CodeSignerBridge.shared
    @StateObject private var observer = MenuBarObserver()

    @State private var showTerminal = false
    @State private var showFinder = false
    @State private var showAppsDrawer = false
    @State private var showFileImporter = false

    var body: some View {
        ZStack {
            /* macOS Sonoma/Sequoia-inspired gradient wallpaper */
            LinearGradient(
                colors: [
                    Color(red: 0.08, green: 0.13, blue: 0.25),
                    Color(red: 0.17, green: 0.24, blue: 0.42),
                    Color(red: 0.29, green: 0.18, blue: 0.36)
                ],
                startPoint: .topLeading,
                endPoint: .bottomTrailing
            )
            .ignoresSafeArea()

            VStack(spacing: 0) {
                /* 1. Top macOS Menu Bar */
                topMenuBar

                /* 2. Floating NSWindow Desktop Canvas */
                ZStack {
                    DesktopCanvasRepresentable()

                    if observer.windowCount == 0 {
                        emptyDesktopWelcome
                    }
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)

                /* 3. Bottom macOS Dock */
                dockBar
                    .padding(.bottom, 8)
            }
        }
        .sheet(isPresented: $showTerminal) {
            TerminalSessionView()
        }
        .sheet(isPresented: $showFinder) {
            FinderSheetView()
        }
        .sheet(isPresented: $showAppsDrawer) {
            appsLauncherSheet
        }
        .fileImporter(
            isPresented: $showFileImporter,
            allowedContentTypes: [.item, .folder],
            allowsMultipleSelection: false
        ) { result in
            if case .success(let urls) = result, let first = urls.first {
                store.importMacArtifact(from: first)
            }
        }
    }

    private var topMenuBar: some View {
        HStack(spacing: 12) {
            Menu {
                Button("Launch AppKit Demo Window") { store.launchBuiltInAppKitDemo() }
                Button("Import macOS Binary / .mbapp...") { showFileImporter = true }
                Divider()
                Button("Close All Windows", role: .destructive) {
                    MBWindowManager.sharedManager().closeAllWindows()
                }
            } label: {
                HStack(spacing: 4) {
                    Image(systemName: "macwindow.on.rectangle")
                    Text("MacBridge")
                        .fontWeight(.semibold)
                }
                .font(.system(size: 13))
                .foregroundStyle(.white)
            }

            Text(observer.activeWindowTitle)
                .font(.system(size: 13, weight: .medium))
                .foregroundStyle(.white.opacity(0.9))
                .lineLimit(1)

            if let menu = observer.activeMenu {
                ForEach(menu.itemArray, id: \.title) { topItem in
                    if let sub = topItem.submenu {
                        Menu(topItem.title) {
                            ForEach(sub.itemArray, id: \.title) { entry in
                                if !entry.isSeparatorItem {
                                    Button(entry.title) {
                                        if let act = entry.action {
                                            _ = NSApplication.sharedApplication.sendAction(act, to: entry.target, from: entry)
                                        }
                                    }
                                }
                            }
                        }
                        .font(.system(size: 12))
                        .foregroundStyle(.white.opacity(0.85))
                    }
                }
            }

            Spacer()

            Text(signer.mode == .jitBypass ? "JIT" : "JIT-Less")
                .font(.system(size: 10, weight: .bold, design: .monospaced))
                .padding(.horizontal, 6)
                .padding(.vertical, 2)
                .background(signer.mode == .jitBypass ? Color.green.opacity(0.35) : Color.orange.opacity(0.35))
                .foregroundStyle(.white)
                .clipShape(Capsule())
        }
        .padding(.horizontal, 12)
        .padding(.vertical, 7)
        .background(.ultraThinMaterial.opacity(0.85))
    }

    private var emptyDesktopWelcome: some View {
        VStack(spacing: 14) {
            Image(systemName: "desktopcomputer")
                .font(.system(size: 46))
                .foregroundStyle(.white.opacity(0.85))
            Text("MacBridge Compatibility Desktop")
                .font(.title3.bold())
                .foregroundStyle(.white)
            Text(store.lastStatusBanner)
                .font(.footnote)
                .foregroundStyle(.white.opacity(0.75))
                .multilineTextAlignment(.center)
                .padding(.horizontal, 28)

            HStack(spacing: 12) {
                Button {
                    store.launchBuiltInAppKitDemo()
                } label: {
                    Label("Run AppKit Demo", systemImage: "macwindow")
                }
                .buttonStyle(.borderedProminent)

                Button {
                    showFileImporter = true
                } label: {
                    Label("Import Mac App", systemImage: "square.and.arrow.down")
                }
                .buttonStyle(.bordered)
                .tint(.white)
            }
        }
        .padding(24)
        .background(.ultraThinMaterial.opacity(0.45), in: RoundedRectangle(cornerRadius: 18))
    }

    private var dockBar: some View {
        HStack(spacing: 18) {
            dockButton(title: "Finder", icon: "folder.fill", tint: .blue) { showFinder = true }
            dockButton(title: "Terminal", icon: "terminal.fill", tint: .green) { showTerminal = true }
            dockButton(title: "Apps", icon: "square.grid.2x2.fill", tint: .purple) { showAppsDrawer = true }
            dockButton(title: "AppKit", icon: "macwindow", tint: .orange) { store.launchBuiltInAppKitDemo() }
            dockButton(title: "Import", icon: "plus.app.fill", tint: .cyan) { showFileImporter = true }
        }
        .padding(.horizontal, 20)
        .padding(.vertical, 10)
        .background(.ultraThinMaterial, in: RoundedRectangle(cornerRadius: 22))
        .overlay(
            RoundedRectangle(cornerRadius: 22)
                .stroke(Color.white.opacity(0.22), lineWidth: 0.75)
        )
    }

    private func dockButton(title: String, icon: String, tint: Color, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            VStack(spacing: 4) {
                Image(systemName: icon)
                    .font(.system(size: 22))
                    .foregroundStyle(.white)
                    .frame(width: 44, height: 44)
                    .background(tint.gradient, in: RoundedRectangle(cornerRadius: 11))
                Text(title)
                    .font(.system(size: 10, weight: .medium))
                    .foregroundStyle(.white.opacity(0.9))
            }
        }
    }

    private var appsLauncherSheet: some View {
        NavigationStack {
            List {
                Section("Installed macOS Apps (.mbapp)") {
                    if store.installedApps.isEmpty {
                        Text("No imported macOS apps yet. Tap Import to retarget an ARM64 Mach-O or .mbapp container on-device.")
                            .font(.footnote)
                            .foregroundStyle(.secondary)
                    } else {
                        ForEach(store.installedApps) { app in
                            Button {
                                showAppsDrawer = false
                                store.launch(app: app)
                            } label: {
                                HStack {
                                    Image(systemName: app.isGUIApp ? "macwindow" : "terminal")
                                        .foregroundStyle(app.isGUIApp ? .blue : .green)
                                    VStack(alignment: .leading) {
                                        Text(app.name).font(.headline)
                                        Text("\(app.compatTier) • Score \(app.compatScore)/100")
                                            .font(.caption)
                                            .foregroundStyle(.secondary)
                                    }
                                }
                            }
                        }
                    }
                }
            }
            .navigationTitle("Applications")
            .toolbar {
                ToolbarItem(placement: .topBarTrailing) {
                    Button("Import") {
                        showAppsDrawer = false
                        showFileImporter = true
                    }
                }
            }
        }
    }
}
