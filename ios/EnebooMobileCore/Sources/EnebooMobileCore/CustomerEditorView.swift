import SwiftUI

public struct CustomerEditorView: View {
    @Environment(\.dismiss) private var dismiss
    @State private var customer: Customer
    @State private var errorMessage: String?
    private let onSave: (Customer) -> Void

    public init(customer: Customer, onSave: @escaping (Customer) -> Void) {
        _customer = State(initialValue: customer)
        self.onSave = onSave
    }

    public var body: some View {
        Form {
            Section("Identificación") {
                LabeledContent("Código") { Text(customer.codcliente) }
                TextField("Nombre", text: $customer.nombre)
                TextField("C.I.F./N.I.F.", text: $customer.cifnif)
                TextField("Nombre comercial", text: Binding(
                    get: { customer.nombreComercial ?? "" },
                    set: { customer.nombreComercial = $0.isEmpty ? nil : $0 }
                ))
            }
            Section("Contacto") {
                TextField("Teléfono", text: Binding(
                    get: { customer.telefono1 ?? "" },
                    set: { customer.telefono1 = $0.isEmpty ? nil : $0 }
                ))
                TextField("Correo electrónico", text: Binding(
                    get: { customer.email ?? "" },
                    set: { customer.email = $0.isEmpty ? nil : $0 }
                ))
            }
            Section {
                Toggle("Cliente de baja", isOn: $customer.debaja)
            }
        }
        .navigationTitle("Editar cliente")
        .toolbar {
            ToolbarItem(placement: .confirmationAction) {
                Button("Guardar") {
                    do {
                        try customer.validate()
                        onSave(customer)
                        dismiss()
                    } catch {
                        errorMessage = "Revisa los campos obligatorios del cliente."
                    }
                }
            }
        }
        .alert("Datos no válidos", isPresented: Binding(
            get: { errorMessage != nil },
            set: { if !$0 { errorMessage = nil } }
        )) {
            Button("Aceptar", role: .cancel) {}
        } message: {
            Text(errorMessage ?? "")
        }
    }
}
