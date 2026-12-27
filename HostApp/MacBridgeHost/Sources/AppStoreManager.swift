import Foundation
import SwiftUI

struct MBInstalledApp: Identifiable, Codable {
    let id: UUID
    let name: String
    let bundlePath: String
    let executablePath: String
    let entryOffset: UInt64
    let isGUIApp: Bool
    let compatScore: Int
    let compatTier: String
}

private struct MBManifestJSON: Codable {
    let format_version: Int?
    let target_platform: String?
    let app_kind: String?
    let main_executable: String?
    let entry_offset: UInt64?
    let patched_binaries: Int?
}

@MainActor
final class AppStoreManager: ObservableObject {
    static let shared = AppStoreManager()

    @Published private(set) var installedApps: [MBInstalledApp] = []
    @Published var lastStatusBanner: String = "MacBridge Desktop Ready"

    private let appsIndexURL: URL

    private init() {
        let vfs = MBVirtualFS.shared()
        try? vfs.bootstrapFilesystem()
        self.appsIndexURL = URL(fileURLWithPath: vfs.applicationsDirectoryPath)
            .appendingPathComponent(".macbridge_apps.json")
        loadInstalledApps()
    }

    func loadInstalledApps() {
        guard let data = try? Data(contentsOf: appsIndexURL),
              let decoded = try? JSONDecoder().decode([MBInstalledApp].self, from: data) else {
            installedApps = []
            return
        }
        installedApps = decoded
    }

    private func saveInstalledApps() {
        if let data = try? JSONEncoder().encode(installedApps) {
            try? data.write(to: appsIndexURL, options: .atomic)
        }
    }

    /// Imports either a pre-packed `.mbapp` folder or a raw macOS ARM64 Mach-O binary,
    /// running our C11 `libmachoretarget` engine directly on-device!
    func importMacArtifact(from sourceURL: URL) {
        let accessed = sourceURL.startAccessingSecurityScopedResource()
        defer { if accessed { sourceURL.stopAccessingSecurityScopedResource() } }

        let fm = FileManager.default
        let appsDir = URL(fileURLWithPath: MBVirtualFS.shared().applicationsDirectoryPath)
        var isDir: ObjCBool = false
        guard fm.fileExists(atPath: sourceURL.path, isDirectory: &isDir) else {
            lastStatusBanner = "Import failed: file not accessible."
            return
        }

        if isDir.boolValue && sourceURL.pathExtension == "mbapp" {
            let dest = appsDir.appendingPathComponent(sourceURL.lastPathComponent)
            try? fm.removeItem(at: dest)
            do {
                try fm.copyItem(at: sourceURL, to: dest)
                let manifestURL = dest.appendingPathComponent("MacBridgeManifest.json")
                let mData = try Data(contentsOf: manifestURL)
                let manifest = try JSONDecoder().decode(MBManifestJSON.self, from: mData)
                let execRel = manifest.main_executable ?? ""
                let execFull = dest.appendingPathComponent(execRel).path
                let isGUI = (manifest.app_kind == "AppKitGUI")
                let app = MBInstalledApp(
                    id: UUID(),
                    name: sourceURL.deletingPathExtension().lastPathComponent,
                    bundlePath: dest.path,
                    executablePath: execFull,
                    entryOffset: manifest.entry_offset ?? 0,
                    isGUIApp: isGUI,
                    compatScore: 95,
                    compatTier: "Tier A (Pre-packed)"
                )
                installedApps.append(app)
                saveInstalledApps()
                lastStatusBanner = "Imported .mbapp: \(app.name)"
            } catch {
                lastStatusBanner = "Failed to import .mbapp: \(error.localizedDescription)"
            }
            return
        }

        /* Raw macOS ARM64 Mach-O binary -> Inspect, Retarget, Verify on-device via C libmachoretarget */
        let baseName = sourceURL.lastPathComponent
        let containerDir = appsDir.appendingPathComponent("\(baseName).mbapp")
        let binDir = containerDir.appendingPathComponent("bin")
        try? fm.createDirectory(at: binDir, withIntermediateDirectories: true)
        let outExecURL = binDir.appendingPathComponent(baseName)

        var report = mb_inspect_report_t()
        let inspStatus = mb_inspect_file(sourceURL.path, &report)
        guard inspStatus == MB_OK else {
            let msg = String(cString: mb_status_string(inspStatus))
            mb_inspect_report_free(&report)
            lastStatusBanner = "Inspect rejected \(baseName): \(msg)"
            return
        }

        let score = Int(report.compat_score)
        let tier = String(cString: mb_tier_name(report.compat_tier))
        var isGUI = false
        if let dylibs = report.dylibs {
            for i in 0..<report.dylib_count {
                let p = withUnsafePointer(to: dylibs[i].original_path) {
                    $0.withMemoryRebound(to: CChar.self, capacity: 512) { String(cString: $0) }
                }
                if p.contains("AppKit") || p.contains("Cocoa") { isGUI = true }
            }
        }
        mb_inspect_report_free(&report)

        var opts = mb_retarget_options_t()
        mb_retarget_options_default(&opts)
        #if targetEnvironment(simulator)
        opts.target_platform = MB_PLATFORM_IOSSIMULATOR
        #endif

        var patchRes = mb_retarget_result_t()
        let patchStatus = mb_retarget_file(sourceURL.path, outExecURL.path, &opts, &patchRes)
        guard patchStatus == MB_OK else {
            lastStatusBanner = "On-device retarget failed: \(String(cString: mb_status_string(patchStatus)))"
            return
        }

        var verifyRep = mb_verify_report_t()
        let verifyStatus = mb_verify_ios_file(outExecURL.path, true, &verifyRep)
        guard verifyStatus == MB_OK else {
            lastStatusBanner = "dyld4 preflight failed (\(verifyRep.error_count) errors)"
            return
        }

        let app = MBInstalledApp(
            id: UUID(),
            name: baseName,
            bundlePath: containerDir.path,
            executablePath: outExecURL.path,
            entryOffset: patchRes.preserved_entryoff,
            isGUIApp: isGUI,
            compatScore: score,
            compatTier: tier
        )
        installedApps.append(app)
        saveInstalledApps()
        lastStatusBanner = "On-device patched \(baseName) (Score \(score)/100, \(tier))"
    }

    func launch(app: MBInstalledApp, onConsoleOutput: ((String, Bool) -> Void)? = nil) {
        let signCheck = CodeSignerBridge.shared.prepareBinaryForExecution(at: app.executablePath)
        guard signCheck.ready else {
            lastStatusBanner = signCheck.note
            return
        }

        let req = MBGuestLaunchRequest()
        req.bundlePath = app.bundlePath
        req.executablePath = app.executablePath
        req.entryOffset = app.entryOffset
        req.isGUIApp = app.isGUIApp
        req.arguments = []
        req.environment = MBVirtualFS.shared().defaultGuestEnvironment()

        lastStatusBanner = "Launching \(app.name)..."
        MBGuestLoader.shared().launchGuest(req, outputHandler: { chunk, isErr in
            onConsoleOutput?(chunk, isErr)
        }, completion: { [weak self] result in
            Task { @MainActor in
                if result.launched {
                    self?.lastStatusBanner = "\(app.name) exited (\(result.exitCode))"
                } else {
                    self?.lastStatusBanner = "Launch failed: \(result.errorMessage ?? "unknown")"
                }
            }
        })
    }

    /// Launches a live interactive macOS AppKit Demo window directly via `MacBridgeAppKit`
    /// so users can immediately experience NSWindow / NSStackView / NSTextField / NSButton / NSMenu / NSAlert!
    func launchBuiltInAppKitDemo() {
        let app = NSApplication.shared

        let menuBar = NSMenu(title: "MainMenu")
        let appMenuItem = NSMenuItem(title: "MacNotes", action: nil, keyEquivalent: "")
        let appMenu = NSMenu(title: "MacNotes")
        appMenu.addItem(withTitle: "About MacBridge AppKit", action: #selector(BuiltInDemoController.showAbout(_:)), keyEquivalent: "")
        appMenu.add(NSMenuItem.separator())
        appMenu.addItem(withTitle: "Quit MacNotes", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
        appMenuItem.submenu = appMenu
        menuBar.add(appMenuItem)
        app.mainMenu = menuBar

        let controller = BuiltInDemoController.shared
        controller.openDemoWindow()
        lastStatusBanner = "Running MacBridgeAppKit Demo Window"
    }
}

/// Pure AppKit-API demo controller proving MacBridgeAppKit renders authentic macOS windows,
/// toolbars, tabs, tables, editors, and alerts natively on UIKit.
final class BuiltInDemoController: NSObject, NSToolbarDelegate, NSTableViewDataSource, NSTableViewDelegate {
    static let shared = BuiltInDemoController()
    private var demoWindow: NSWindow?
    private var textView: NSTextView?
    private var statusLabel: NSTextField?
    private var tableRows: [(String, String)] = [
        ("MacBridgeAppKit", "NSWindow, NSToolbar, NSTableView, NSTabView, NSNib"),
        ("MacBridgeRuntime", "dlopen + LC_MAIN + MBFishhook POSIX Interpose"),
        ("MachORetarget", "FAT Thin + __PAGEZERO + /Versions/ Flatten"),
        ("MachOSign", "SHA-256 v0x20400 CodeDirectory + SuperBlob")
    ]

    func openDemoWindow() {
        let win = NSWindow(
            contentRect: NSMakeRect(20, 20, 380, 380),
            styleMask: [.titled, .closable, .miniaturizable, .resizable],
            backing: .buffered,
            defer: false
        )
        win.title = "MacStudio Demo (AppKit Phase 3)"

        /* Attach interactive macOS NSToolbar under titlebar */
        let toolbar = NSToolbar(identifier: "MainDemoToolbar")
        toolbar.delegate = self
        win.toolbar = toolbar

        /* Multi-tab interface using NSTabView */
        let tabView = NSTabView(frame: NSMakeRect(0, 0, 380, 306))
        tabView.autoresizingMask = [.widthSizable, .heightSizable]

        /* Tab 1: Editor + Controls */
        let editorTab = NSTabViewItem(identifier: "editor")
        editorTab.label = "Notes"
        let stack = NSStackView(frame: NSMakeRect(0, 0, 360, 250))
        stack.orientation = .vertical
        stack.spacing = 8
        stack.edgeInsets = UIEdgeInsets(top: 10, left: 10, bottom: 10, right: 10)
        stack.autoresizingMask = [.widthSizable, .heightSizable]

        let editor = NSTextView(frame: NSMakeRect(0, 0, 340, 150))
        editor.string = "Hello from MacBridge AppKit Phase 3!\nTry the NSToolbar buttons above, switch to the 'Modules' NSTableView tab, or drag the window chrome."
        self.textView = editor
        stack.addArrangedSubview(editor)

        let status = NSTextField(labelWithString: "Status: NSToolbar + NSTabView + NSTableView Active")
        status.font = NSFont.systemFont(ofSize: 12)
        status.textColor = NSColor.secondaryLabel()
        self.statusLabel = status
        stack.addArrangedSubview(status)
        editorTab.view = stack
        tabView.add(editorTab)

        /* Tab 2: Multi-column NSTableView */
        let tableTab = NSTabViewItem(identifier: "modules")
        tableTab.label = "Modules"
        let table = NSTableView(frame: NSMakeRect(0, 0, 360, 250))
        table.autoresizingMask = [.widthSizable, .heightSizable]
        table.usesAlternatingRowBackgroundColors = true
        table.addTableColumn(NSTableColumn(identifier: "name"))
        table.addTableColumn(NSTableColumn(identifier: "detail"))
        table.dataSource = self
        table.delegate = self
        tableTab.view = table
        tabView.add(tableTab)

        win.contentView.addSubview(tabView)
        win.center()
        win.makeKeyAndOrderFront(nil)
        self.demoWindow = win
    }

    /* ---- NSToolbarDelegate ---- */

    func toolbarDefaultItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItemIdentifier] {
        return [
            "save" as NSString,
            "about" as NSString,
            NSToolbarFlexibleSpaceItemIdentifier as NSString,
            "close" as NSString
        ]
    }

    func toolbar(_ toolbar: NSToolbar, itemForItemIdentifier itemIdentifier: NSToolbarItemIdentifier, willBeInsertedIntoToolbar flag: Bool) -> NSToolbarItem? {
        let idStr = itemIdentifier as String
        let item = NSToolbarItem(itemIdentifier: idStr)
        if idStr == "save" {
            item.label = "Save"
            item.target = self
            item.action = #selector(saveNote(_:))
        } else if idStr == "about" {
            item.label = "About"
            item.target = self
            item.action = #selector(showAbout(_:))
        } else if idStr == "close" {
            item.label = "Close"
            item.target = demoWindow
            item.action = #selector(NSWindow.performClose(_:))
        }
        return item
    }

    /* ---- NSTableViewDataSource / Delegate ---- */

    func numberOfRows(in tableView: NSTableView) -> Int {
        return tableRows.count
    }

    func tableView(_ tableView: NSTableView, objectValueFor tableColumn: NSTableColumn?, row: Int) -> Any? {
        let entry = tableRows[row]
        return (tableColumn?.identifier == "name") ? entry.0 : entry.1
    }

    func tableViewSelectionDidChange(_ notification: Notification) {
        guard let tv = notification.object as? NSTableView, tv.selectedRow >= 0, tv.selectedRow < tableRows.count else { return }
        statusLabel?.stringValue = "Selected: \(tableRows[tv.selectedRow].0)"
    }

    @objc func saveNote(_ sender: Any?) {
        let panel = NSSavePanel()
        panel.nameFieldStringValue = "MacNote.txt"
        panel.begin { [weak self] response in
            guard response == NSModalResponseOK, let url = panel.url else { return }
            let text = self?.textView?.string ?? ""
            try? text.write(to: url, atomically: true, encoding: .utf8)
            self?.statusLabel?.stringValue = "Saved: \(url.lastPathComponent)"
        }
    }

    @objc func showAbout(_ sender: Any?) {
        let alert = NSAlert()
        alert.messageText = "MacBridge Phase 3"
        alert.informativeText = "Running NSToolbar, NSTabView, NSTableView, NSTextView, and NSAlert natively via MacBridgeAppKit."
        alert.addButton(withTitle: "Awesome")
        if let win = demoWindow {
            alert.beginSheetModal(for: win) { _ in }
        }
    }
}
