import SwiftUI

@main
struct EnebooMobileApp: App {
    private let repository = InMemoryCustomerRepository(customers: [
        Customer(codcliente: "000001", nombre: "Cliente de prueba", cifnif: "B12345678", telefono1: "954 000 000", codserie: "A"),
        Customer(codcliente: "000002", nombre: "Distribuciones Sevilla", cifnif: "B87654321", telefono1: "955 000 000", codserie: "A")
    ])

    var body: some Scene {
        WindowGroup {
            CustomerListView(repository: repository)
        }
    }
}
