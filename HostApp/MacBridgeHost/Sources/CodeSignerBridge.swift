import Foundation
import Security

/// Tracks iOS sideloading execution mode (JIT vs JIT-less re-signing, matching LiveContainer architecture).
enum MBSigningMode: String {
    case jitBypass = "JIT Active (Unsigned / Ad-Hoc dlopen)"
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
        if MBGuestLoader.sharedLoader().isJITEnabled() {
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

    /// Writes a fresh Apple v0x20400 SHA-256 SuperBlob + CodeDirectory onto a retargeted binary using C11 `Core/MachOSign`.
    func signBinaryAdHocOnDevice(at path: String, identifier: String) -> (ok: Bool, detail: String) {
        var opts = mb_codesign_options_t()
        return identifier.withCString { idPtr in
            mb_codesign_options_default(&opts, idPtr)
            var res = mb_codesign_result_t()
            let st = mb_codesign_file(path, path, &opts, &res)
            guard st == MB_OK else {
                return (false, "MachOSign failed: \(String(cString: mb_status_string(st)))")
            }
            var verify = mb_codesign_verify_t()
            let vst = mb_codesign_verify_file(path, &verify)
            guard vst == MB_OK, verify.valid else {
                return (false, "Signature self-check failed")
            }
            return (true, "Signed \(verify.verified_pages) pages (v0x\(String(verify.version, radix: 16)))")
        }
    }

    /// Preflights and signs a patched guest binary before `dlopen()`.
    func prepareBinaryForExecution(at path: String, identifier: String = "com.macbridge.guest") -> (ready: Bool, note: String) {
        refreshStatus()
        switch mode {
        case .jitBypass:
            let signed = signBinaryAdHocOnDevice(at: path, identifier: identifier)
            return (signed.ok, "JIT Active • \(signed.detail)")
        case .jitLessCert:
            let signed = signBinaryAdHocOnDevice(at: path, identifier: identifier)
            return (signed.ok, "JIT-Less (\(certificateCommonName ?? "Dev")) • \(signed.detail)")
        case .unconfigured:
            return (false, "Enable JIT (StikDebug / SideStore) or import your SideStore P12 certificate to dlopen external macOS binaries.")
        }
    }
}
