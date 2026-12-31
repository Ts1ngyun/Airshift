// CryptoKit performs authentication before any plaintext reaches the caller.
// AIRSHIFT uses one key per distribution purpose, never a GitHub credential.
import Foundation
import CryptoKit

@_cdecl("air_gcm_open")
public func airGCMOpen(_ key: UnsafePointer<UInt8>, _ input: UnsafePointer<UInt8>, _ length: Int,
                       _ aad: UnsafePointer<UInt8>, _ count: Int, _ output: UnsafeMutablePointer<UInt8>) -> Int32 {
    guard length > 28, length <= (1<<20) + 28, count > 0, count <= 1024 else { return 0 }
    do {
        let secret = SymmetricKey(data: Data(bytes: key, count: 32))
        let box = try AES.GCM.SealedBox(combined: Data(bytes: input, count: length))
        let plain = try AES.GCM.open(box, using: secret, authenticating: Data(bytes: aad, count: count))
        guard plain.count == length - 28 else { return 0 }
        plain.copyBytes(to: output, count: plain.count)
        return 1
    } catch { return 0 }
}

@_cdecl("air_ed25519_verify")
public func airVerify(_ key: UnsafePointer<UInt8>, _ input: UnsafePointer<UInt8>, _ length: Int,
                      _ signature: UnsafePointer<UInt8>) -> Int32 {
    guard length > 0, length <= (2<<20) else { return 0 }
    do {
        let publicKey = try Curve25519.Signing.PublicKey(rawRepresentation: Data(bytes: key, count: 32))
        return publicKey.isValidSignature(Data(bytes: signature, count: 64),
                                          for: Data(bytes: input, count: length)) ? 1 : 0
    } catch { return 0 }
}
