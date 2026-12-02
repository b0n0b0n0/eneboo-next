import SwiftUI

@MainActor
public final class CustomerListViewModel: ObservableObject {
    @Published public private(set) var customers: [Customer] = []
    @Published public var query = ""
    @Published public private(set) var errorMessage: String?

    private let repository: any CustomerRepository
    private var searchTask: Task<Void, Never>?

    public init(repository: any CustomerRepository) {
        self.repository = repository
    }

    public func load() {
        searchTask?.cancel()
        searchTask = Task { [weak self] in
            guard let self else { return }
            do {
                let results = try await repository.search(text: query)
                guard !Task.isCancelled else { return }
                customers = results
                errorMessage = nil
            } catch {
                errorMessage = error.localizedDescription
            }
        }
    }

    public func save(_ customer: Customer) {
        searchTask?.cancel()
        searchTask = Task { [weak self] in
            guard let self else { return }
            do {
                try await repository.save(customer)
                let results = try await repository.search(text: query)
                guard !Task.isCancelled else { return }
                customers = results
                errorMessage = nil
            } catch {
                errorMessage = error.localizedDescription
            }
        }
    }

    public func clearError() {
        errorMessage = nil
    }
}

public struct CustomerListView: View {
    @StateObject private var viewModel: CustomerListViewModel

    public init(repository: any CustomerRepository) {
        _viewModel = StateObject(wrappedValue: CustomerListViewModel(repository: repository))
    }

    public var body: some View {
        NavigationStack {
            List(viewModel.customers) { customer in
                NavigationLink {
                    CustomerEditorView(customer: customer) { updated in
                        viewModel.save(updated)
                    }
                } label: {
                    VStack(alignment: .leading, spacing: 4) {
                        Text(customer.nombre).font(.headline)
                        Text("\(customer.codcliente) · \(customer.cifnif)")
                            .font(.subheadline)
                            .foregroundStyle(.secondary)
                        if let phone = customer.telefono1, !phone.isEmpty {
                            Text(phone).font(.caption).foregroundStyle(.secondary)
                        }
                    }
                    .padding(.vertical, 4)
                }
            }
            .navigationTitle("Clientes")
            .searchable(text: $viewModel.query, prompt: "Buscar cliente")
            .refreshable { viewModel.load() }
            .overlay {
                if viewModel.customers.isEmpty && viewModel.errorMessage == nil {
                    VStack(spacing: 8) {
                        Image(systemName: "person.2")
                            .font(.largeTitle)
                            .foregroundStyle(.secondary)
                        Text("Sin clientes")
                            .foregroundStyle(.secondary)
                    }
                }
            }
            .task { viewModel.load() }
            .onChange(of: viewModel.query) { _ in viewModel.load() }
            .alert("No se pudo cargar", isPresented: Binding(
                get: { viewModel.errorMessage != nil },
                set: { if !$0 { viewModel.clearError() } }
            )) {
                Button("Aceptar", role: .cancel) {}
            } message: {
                Text(viewModel.errorMessage ?? "Error desconocido")
            }
        }
    }
}
