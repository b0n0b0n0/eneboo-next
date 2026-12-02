import Foundation

public protocol CustomerRepository: Sendable {
    func search(text: String) async throws -> [Customer]
    func save(_ customer: Customer) async throws
}

public actor InMemoryCustomerRepository: CustomerRepository {
    private var customers: [String: Customer]

    public init(customers: [Customer] = []) {
        self.customers = Dictionary(uniqueKeysWithValues: customers.map { ($0.id, $0) })
    }

    public func search(text: String) async throws -> [Customer] {
        let query = text.trimmingCharacters(in: .whitespacesAndNewlines).localizedLowercase
        return customers.values
            .filter { query.isEmpty || $0.codcliente.localizedLowercase.contains(query) || $0.nombre.localizedLowercase.contains(query) }
            .sorted { $0.nombre.localizedCaseInsensitiveCompare($1.nombre) == .orderedAscending }
    }

    public func save(_ customer: Customer) async throws {
        try customer.validate()
        customers[customer.id] = customer
    }
}
