import Foundation
import Security

public protocol AccessTokenStore: Sendable {
    func read() throws -> String?
    func save(_ token: String) throws
    func delete() throws
}

public enum AccessTokenStoreError: Error, Equatable {
    case keychain(OSStatus)
}

public final class KeychainAccessTokenStore: AccessTokenStore, @unchecked Sendable {
    private let service: String
    private let account: String

    public init(service: String = "com.eneboo.mobile", account: String = "api-token") {
        self.service = service
        self.account = account
    }

    public func read() throws -> String? {
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: account,
            kSecReturnData as String: true,
            kSecMatchLimit as String: kSecMatchLimitOne
        ]
        var result: CFTypeRef?
        let status = SecItemCopyMatching(query as CFDictionary, &result)
        if status == errSecItemNotFound { return nil }
        guard status == errSecSuccess else { throw AccessTokenStoreError.keychain(status) }
        guard let data = result as? Data else { throw AccessTokenStoreError.keychain(errSecDecode) }
        return String(data: data, encoding: .utf8)
    }

    public func save(_ token: String) throws {
        let data = Data(token.utf8)
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: account
        ]
        let attributes: [String: Any] = [kSecValueData as String: data]
        let updateStatus = SecItemUpdate(query as CFDictionary, attributes as CFDictionary)
        if updateStatus == errSecItemNotFound {
            var insert = query
            insert[kSecValueData as String] = data
            let insertStatus = SecItemAdd(insert as CFDictionary, nil)
            guard insertStatus == errSecSuccess else { throw AccessTokenStoreError.keychain(insertStatus) }
        } else if updateStatus != errSecSuccess {
            throw AccessTokenStoreError.keychain(updateStatus)
        }
    }

    public func delete() throws {
        let query: [String: Any] = [
            kSecClass as String: kSecClassGenericPassword,
            kSecAttrService as String: service,
            kSecAttrAccount as String: account
        ]
        let status = SecItemDelete(query as CFDictionary)
        guard status == errSecSuccess || status == errSecItemNotFound else {
            throw AccessTokenStoreError.keychain(status)
        }
    }
}

public struct StoredTokenProvider: Sendable {
    private let store: any AccessTokenStore

    public init(store: any AccessTokenStore) {
        self.store = store
    }

    public func token() throws -> String? {
        try store.read()
    }
}
