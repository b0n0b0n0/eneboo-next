import Foundation

public enum RemoteRepositoryError: Error, Equatable {
    case invalidResponse
    case httpStatus(Int)
    case invalidURL
}

public final class URLSessionCustomerRepository: CustomerRepository, @unchecked Sendable {
    public typealias AccessTokenProvider = @Sendable () async throws -> String?

    private let baseURL: URL
    private let endpoint: String
    private let session: URLSession
    private let encoder: JSONEncoder
    private let decoder: JSONDecoder
    private let accessTokenProvider: AccessTokenProvider

    public init(
        baseURL: URL,
        endpoint: String = "customers",
        session: URLSession = .shared,
        encoder: JSONEncoder = JSONEncoder(),
        decoder: JSONDecoder = JSONDecoder(),
        accessTokenProvider: @escaping AccessTokenProvider = { nil }
    ) {
        self.baseURL = baseURL
        self.endpoint = endpoint.trimmingCharacters(in: CharacterSet(charactersIn: "/"))
        self.session = session
        self.encoder = encoder
        self.decoder = decoder
        self.accessTokenProvider = accessTokenProvider
    }

    public convenience init(
        baseURL: URL,
        endpoint: String = "customers",
        session: URLSession = .shared,
        tokenStore: any AccessTokenStore
    ) {
        let provider = StoredTokenProvider(store: tokenStore)
        self.init(
            baseURL: baseURL,
            endpoint: endpoint,
            session: session,
            accessTokenProvider: { try provider.token() }
        )
    }

    public func search(text: String) async throws -> [Customer] {
        guard var components = URLComponents(url: baseURL.appendingPathComponent(endpoint), resolvingAgainstBaseURL: false) else {
            throw RemoteRepositoryError.invalidURL
        }
        let query = text.trimmingCharacters(in: .whitespacesAndNewlines)
        components.queryItems = query.isEmpty ? nil : [URLQueryItem(name: "search", value: query)]
        guard let url = components.url else { throw RemoteRepositoryError.invalidURL }

        var request = URLRequest(url: url)
        request.httpMethod = "GET"
        request.setValue("application/json", forHTTPHeaderField: "Accept")
        try await authorize(&request)
        let (data, response) = try await session.data(for: request)
        try validate(response)
        return try decoder.decode([Customer].self, from: data)
    }

    public func save(_ customer: Customer) async throws {
        try customer.validate()
        let url = baseURL.appendingPathComponent(endpoint).appendingPathComponent(customer.id)
        var request = URLRequest(url: url)
        request.httpMethod = "PUT"
        request.httpBody = try encoder.encode(customer)
        request.setValue("application/json", forHTTPHeaderField: "Content-Type")
        request.setValue("application/json", forHTTPHeaderField: "Accept")
        try await authorize(&request)
        let (_, response) = try await session.data(for: request)
        try validate(response)
    }

    private func validate(_ response: URLResponse) throws {
        guard let httpResponse = response as? HTTPURLResponse else {
            throw RemoteRepositoryError.invalidResponse
        }
        guard (200..<300).contains(httpResponse.statusCode) else {
            throw RemoteRepositoryError.httpStatus(httpResponse.statusCode)
        }
    }

    private func authorize(_ request: inout URLRequest) async throws {
        if let token = try await accessTokenProvider(), !token.isEmpty {
            request.setValue("Bearer \(token)", forHTTPHeaderField: "Authorization")
        }
    }
}
