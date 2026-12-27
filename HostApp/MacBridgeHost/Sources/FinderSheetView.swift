import SwiftUI

struct FinderSheetView: View {
    @State private var currentPath: String = MBVirtualFS.sharedFS().macRootPath
    @State private var entries: [String] = []

    var body: some View {
        NavigationStack {
            List {
                Section(header: Text(MBVirtualFS.sharedFS().displayPath(forSandboxPath: currentPath))) {
                    if currentPath != MBVirtualFS.sharedFS().macRootPath {
                        Button {
                            currentPath = URL(fileURLWithPath: currentPath).deletingLastPathComponent().path
                            reload()
                        } label: {
                            Label(".. (Parent Directory)", systemImage: "arrow.up.doc")
                        }
                    }

                    ForEach(entries, id: \.self) { name in
                        let full = URL(fileURLWithPath: currentPath).appendingPathComponent(name).path
                        let isDir = isDirectory(full)
                        Button {
                            if isDir {
                                currentPath = full
                                reload()
                            }
                        } label: {
                            HStack {
                                Image(systemName: isDir ? "folder.fill" : "doc.text")
                                    .foregroundStyle(isDir ? .blue : .secondary)
                                Text(name)
                                    .foregroundStyle(.primary)
                                Spacer()
                                if isDir {
                                    Image(systemName: "chevron.right")
                                        .font(.caption)
                                        .foregroundStyle(.tertiary)
                                }
                            }
                        }
                    }
                }
            }
            .navigationTitle("Finder (Virtual MacRoot)")
            .navigationBarTitleDisplayMode(.inline)
            .onAppear { reload() }
        }
    }

    private func reload() {
        let items = (try? FileManager.default.contentsOfDirectory(atPath: currentPath)) ?? []
        entries = items.sorted()
    }

    private func isDirectory(_ path: String) -> Bool {
        var isDir: ObjCBool = false
        return FileManager.default.fileExists(atPath: path, isDirectory: &isDir) && isDir.boolValue
    }
}
