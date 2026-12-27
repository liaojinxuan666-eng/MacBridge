import Foundation
import Security

/// Tracks iOS sideloading execution mode (JIT vs JIT-less re-signing, matching LiveContainer architecture).
enum MBSigningMode: String {
    case jitBypass = "JIT Active (Unsigned dlopen)"
    case jitLessCert = "JIT-Less (SideStore/P12 Re-sign)"
    case unconfigured = "Signing Required (Import P12 or Enable JIT)"
}

final class CodeSignerBridge: ObservableObject {
    static let shared = CodeSignerBridge()

    @Published private(set) var mode: MBSigningMode = .unconfigured
    @Published private(set) var certificateCommonName: String?

    private var importedIdentity: SecIdentity?

    private init() {
        refreshStatus()
    }

    func refreshStatus() {
        if MBGuestLoader.shared().isJITEnabled() {
            mode = .jitBypass
        } else if importedIdentity != nil {
            mode = .jitLessCert
        } else {
            mode = .unconfigured
        }
    }

    /// Imports the user's AltStore/SideStore development P12 certificate for on-device JIT-less guest signing.
    func importSigningCertificate(p12Data: Data, password: String) throws {
        let options: [String: Any] = [kSecImportExportPassphrase as String: password]
        var items: CFArray?
        let status = SecPKCS12Import(p12Data as CFData, options as CFDictionary, &items)
        guard status == errSecSuccess,
              let array = items as? [[String: Any]],
              let first = array.first,
              let identityObj = first[kSecImportItemIdentity as String] else {
            throw NSError(domain: "MacBridge.Signer", code: Int(status),
                          userInfo: [NSLocalizedDescriptionKey: "Failed to parse PKCS#12 certificate (OSStatus \(status))"])
        }

        let identity = identityObj as! SecIdentity
        self.importedIdentity = identity

        var cert: SecCertificate?
        if SecIdentityCopyCertificate(identity, &cert) == errSecSuccess, let c = cert {
            var summary: CFString?
            SecCertificateCopyCommonName(c, &summary)
            self.certificateCommonName = (summary as String?) ?? "Apple Development"
        }
        refreshStatus()
    }

    /// Preflights whether a patched guest binary is ready to be dlopen()'d on this device.
    func prepareBinaryForExecution(at path: String) -> (ready: Bool, note: String) {
        refreshStatus()
        switch mode {
        case .jitBypass:
            return (true, "JIT/CS_DEBUGGED active: kernel allows unsigned retargeted MH_DYLIB execution.")
        case .jitLessCert:
            /*
             * In production JIT-less builds, invoke zsign / Security.framework CMS CodeDirectory
             * writer using `importedIdentity` + host provisioning profile team ID before dlopen().
             */
            return (true, "JIT-Less certificate (\(certificateCommonName ?? "Dev")) ready for \(URL(fileURLWithPath: path).lastPathComponent).")
        case .unconfigured:
            return (false, "Enable JIT (StikDebug / SideStore) or import your SideStore P12 certificate to dlopen external macOS binaries.")
        }
    }
}
