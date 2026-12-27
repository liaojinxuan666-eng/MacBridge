import SwiftUI

struct TerminalSessionView: View {
    @ObservedObject var store = AppStoreManager.shared
    @State private var outputLog: String = "MacBridge Terminal (Darwin ARM64 Compatibility Shell)\nType 'help', 'sw_vers', 'ls ~', or 'run <appname>'.\n\n"
    @State private var commandInput: String = ""
    @State private var cwd: String = MBVirtualFS.sharedFS().homeDirectoryPath

    var body: some View {
        NavigationStack {
            VStack(spacing: 0) {
                ScrollViewReader { proxy in
                    ScrollView {
                        Text(outputLog)
                            .font(.system(size: 13, design: .monospaced))
                            .foregroundStyle(.green)
                            .frame(maxWidth: .infinity, alignment: .leading)
                            .padding(12)
                            .id("bottom")
                    }
                    .background(Color.black)
                    .onChange(of: outputLog) { _ in
                        proxy.scrollTo("bottom", anchor: .bottom)
                    }
                }

                HStack(spacing: 8) {
                    Text("\(MBVirtualFS.sharedFS().displayPath(forSandboxPath: cwd)) %")
                        .font(.system(size: 13, weight: .semibold, design: .monospaced))
                        .foregroundStyle(.cyan)
                    TextField("Enter macOS command...", text: $commandInput)
                        .font(.system(size: 13, design: .monospaced))
                        .textInputAutocapitalization(.never)
                        .autocorrectionDisabled()
                        .foregroundStyle(.white)
                        .onSubmit { executeLine() }
                    Button("Run") { executeLine() }
                        .buttonStyle(.borderedProminent)
                        .controlSize(.small)
                }
                .padding(10)
                .background(Color(white: 0.12))
            }
            .navigationTitle("MacBridge Terminal")
            .navigationBarTitleDisplayMode(.inline)
        }
    }

    private func executeLine() {
        let trimmed = commandInput.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmed.isEmpty else { return }
        commandInput = ""

        let disp = MBVirtualFS.sharedFS().displayPath(forSandboxPath: cwd)
        outputLog += "\(disp) % \(trimmed)\n"

        let parts = trimmed.split(separator: " ").map(String.init)
        guard let cmd = parts.first else { return }
        let args = Array(parts.dropFirst())

        if cmd == "clear" {
            outputLog = ""
            return
        }
        if cmd == "cd" {
            let target = args.first ?? "~"
            let resolved = (target.hasPrefix("/") || target.hasPrefix("~"))
                ? MBVirtualFS.sharedFS().resolveMacPath(toSandbox: target)
                : URL(fileURLWithPath: cwd).appendingPathComponent(target).path
            var isDir: ObjCBool = false
            if FileManager.default.fileExists(atPath: resolved, isDirectory: &isDir), isDir.boolValue {
                cwd = resolved
            } else {
                outputLog += "cd: no such directory: \(target)\n"
            }
            return
        }
        if cmd == "run", let appName = args.first {
            if let app = store.installedApps.first(where: { $0.name.lowercased() == appName.lowercased() }) {
                store.launch(app: app) { chunk, _ in
                    outputLog += chunk
                }
            } else {
                outputLog += "run: no installed .mbapp named '\(appName)'\n"
            }
            return
        }

        _ = MBProcessBridge.sharedBridge().runBuiltinCommand(cmd, arguments: args, workingDirectory: cwd) { chunk, _ in
            outputLog += chunk
        }
    }
}
