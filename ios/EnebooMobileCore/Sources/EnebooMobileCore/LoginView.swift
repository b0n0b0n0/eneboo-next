import SwiftUI

@MainActor
public final class LoginViewModel: ObservableObject {
    @Published public var username = ""
    @Published public var password = ""
    @Published public private(set) var isLoading = false
    @Published public private(set) var errorMessage: String?
    @Published public private(set) var isAuthenticated = false

    private let service: URLSessionAuthenticationService
    private let tokenStore: any AccessTokenStore

    public init(service: URLSessionAuthenticationService, tokenStore: any AccessTokenStore) {
        self.service = service
        self.tokenStore = tokenStore
        isAuthenticated = (try? tokenStore.read()) != nil
    }

    public func login() {
        guard !username.isEmpty, !password.isEmpty else {
            errorMessage = "Introduce usuario y contraseña."
            return
        }
        isLoading = true
        errorMessage = nil
        Task {
            do {
                _ = try await service.login(LoginCredentials(username: username, password: password))
                isAuthenticated = true
            } catch {
                errorMessage = "No se pudo iniciar sesión."
            }
            isLoading = false
        }
    }

    public func logout() {
        try? service.logout()
        isAuthenticated = false
        password = ""
    }

    public func clearError() {
        errorMessage = nil
    }
}

public struct LoginView: View {
    @StateObject private var viewModel: LoginViewModel

    public init(viewModel: LoginViewModel) {
        _viewModel = StateObject(wrappedValue: viewModel)
    }

    public var body: some View {
        NavigationStack {
            Form {
                Section("Acceso a Eneboo") {
                    TextField("Usuario", text: $viewModel.username)
                        .textContentType(.username)
                    SecureField("Contraseña", text: $viewModel.password)
                        .textContentType(.password)
                }
                Section {
                    Button(viewModel.isLoading ? "Conectando…" : "Iniciar sesión") {
                        viewModel.login()
                    }
                    .disabled(viewModel.isLoading)
                }
            }
            .navigationTitle("Eneboo")
            .alert("Error de acceso", isPresented: Binding(
                get: { viewModel.errorMessage != nil },
                set: { if !$0 { viewModel.clearError() } }
            )) {
                Button("Aceptar", role: .cancel) {}
            } message: {
                Text(viewModel.errorMessage ?? "")
            }
        }
    }
}
