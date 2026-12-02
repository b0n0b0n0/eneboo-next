import Foundation

public struct Customer: Codable, Equatable, Identifiable, Sendable {
    public let codcliente: String
    public var nombre: String
    public var cifnif: String
    public var nombreComercial: String?
    public var telefono1: String?
    public var email: String?
    public var codserie: String
    public var debaja: Bool

    public var id: String { codcliente }

    public init(
        codcliente: String,
        nombre: String,
        cifnif: String,
        nombreComercial: String? = nil,
        telefono1: String? = nil,
        email: String? = nil,
        codserie: String,
        debaja: Bool = false
    ) {
        self.codcliente = codcliente
        self.nombre = nombre
        self.cifnif = cifnif
        self.nombreComercial = nombreComercial
        self.telefono1 = telefono1
        self.email = email
        self.codserie = codserie
        self.debaja = debaja
    }

    public func validate() throws {
        if codcliente.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
            throw CustomerValidationError.empty(field: "codcliente")
        }
        if codcliente.count > 6 {
            throw CustomerValidationError.tooLong(field: "codcliente", maximum: 6)
        }
        if nombre.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
            throw CustomerValidationError.empty(field: "nombre")
        }
        if cifnif.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
            throw CustomerValidationError.empty(field: "cifnif")
        }
        if codserie.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
            throw CustomerValidationError.empty(field: "codserie")
        }
    }
}

public enum CustomerValidationError: Error, Equatable {
    case empty(field: String)
    case tooLong(field: String, maximum: Int)
}
