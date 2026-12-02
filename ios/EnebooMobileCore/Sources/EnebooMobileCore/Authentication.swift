import Foundation

public struct LoginCredentials: Codable, Equatable, Sendable {
    public let username: String
    public let password: String

    public init(username: String, password: String) {
        self.username = username
        self.password = password
    }
}

public struct AuthSession: Codable, Equatable, Sendable {
    public let accessToken: String
    public let expiresAt: Date?

    public init(accessToken: String, expiresAt: Date? = nil) {
        self.accessToken = accessToken
        self.expiresAt = expiresAt
    }
}

public enum AuthenticationError: Error, Equatable {
    case invalidResponse
    case httpStatus(Int)
    case invalidSession
}

public final class URLSessionAuthenticationService: @unchecked Sendable {
    private let baseURL: URL
    private let session: URLSession
    private let tokenStore: any AccessTokenStore
    private let encoder: JSONEncoder
    private let decoder: JSONDecoder

    public init(
        baseURL: URL,
        session: URLSession = .shared,
        tokenStore: any AccessTokenStore,
        encoder: JSONEncoder = JSONEncoder(),
        decoder: JSONDecoder = JSONDecoder()
    ) {
        self.baseURL = baseURL
        self.session = session
        self.tokenStore = tokenStore
        self.encoder = encoder
        self.decoder = decoder
    }

    public func login(_ credentials: LoginCredentials) async throws -> AuthSession {
        let url = baseURL.appendingPathComponent("auth/login")
        var request = URLRequest(url: url)
        request.httpMethod = "POST"
        request.httpBody = try encoder.encode(credentials)
        request.setValue("application/json", forHTTPHeaderField: "Content-Type")
        request.setValue("application/json", forHTTPHeaderField: "Accept")

        let (data, response) = try await session.data(for: request)
        guard let httpResponse = response as? HTTPURLResponse else {
            throw AuthenticationError.invalidResponse
        }
        guard (200..<300).contains(httpResponse.statusCode) else {
            throw AuthenticationError.httpStatus(httpResponse.statusCode)
        }
        let authSession = try decoder.decode(AuthSession.self, from: data)
        guard !authSession.accessToken.isEmpty else { throw AuthenticationError.invalidSession }
        try tokenStore.save(authSession.accessToken)
        return authSession
    }

    public func logout() throws {
        try tokenStore.delete()
    }
}
