import Foundation
import XCTest
@testable import EnebooMobileCore

final class ModuleManifestTests: XCTestCase {
    func testParsesLegacyManifestAndDependencies() throws {
        let xml = """
        <!DOCTYPE MODULE>
        <MODULE>
          <name>flfactteso</name>
          <version>232</version>
          <entryclass>flfactteso</entryclass>
          <dependencies>
            <dependency>flfactppal</dependency>
            <dependency>flfacturac</dependency>
          </dependencies>
        </MODULE>
        """

        let manifest = try ModuleManifestParser().parse(data: Data(xml.utf8))
        XCTAssertEqual(manifest.name, "flfactteso")
        XCTAssertEqual(manifest.version, "232")
        XCTAssertEqual(manifest.dependencies, ["flfactppal", "flfacturac"])
    }

    func testParsesModulePresentationMetadata() throws {
        let xml = """
        <MODULE><name>flfactalma</name><alias>Almacén</alias><area>F</area>
        <areaname>Facturación</areaname><version>232</version><flversion>2.3</flversion>
        <icon>flfactalma.xpm</icon><description>Control de almacén</description></MODULE>
        """

        let manifest = try ModuleManifestParser().parse(data: Data(xml.utf8))
        XCTAssertEqual(manifest.alias, "Almacén")
        XCTAssertEqual(manifest.area, "F")
        XCTAssertEqual(manifest.areaName, "Facturación")
        XCTAssertEqual(manifest.frameworkVersion, "2.3")
        XCTAssertEqual(manifest.icon, "flfactalma.xpm")
        XCTAssertEqual(manifest.description, "Control de almacén")
    }

    func testResolvesModuleLoadOrder() throws {
        let registry = try ModuleRegistry([
            ModuleManifest(name: "flfactteso", dependencies: ["flfactppal", "flfacturac"]),
            ModuleManifest(name: "flfacturac", dependencies: ["flfactppal"]),
            ModuleManifest(name: "flfactppal")
        ])

        XCTAssertEqual(try registry.loadOrder().map(\.name), ["flfactppal", "flfacturac", "flfactteso"])
    }

    func testParsesLegacyLatin1WithoutEncodingDeclaration() throws {
        let prefix = "<MODULE><name>facturaci\u{00F3}n</name></MODULE>"
        let data = Data(prefix.data(using: .isoLatin1)!)

        let manifest = try ModuleManifestParser().parse(data: data)
        XCTAssertEqual(manifest.name, "facturación")
    }

    func testRejectsMissingDependency() {
        XCTAssertThrowsError(try ModuleRegistry([
            ModuleManifest(name: "flfactalma", dependencies: ["flfactppal"])
        ])) { error in
            XCTAssertEqual(error as? ModuleManifestError,
                           .missingDependency(module: "flfactalma", dependency: "flfactppal"))
        }
    }

    func testLoadsCatalogFromResourceDirectories() throws {
        let root = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: root) }
        try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)

        let modules: [(String, String)] = [
            ("flfactppal", "<MODULE><name>flfactppal</name></MODULE>"),
            ("flfacturac", "<MODULE><name>flfacturac</name><dependencies><dependency>flfactppal</dependency></dependencies></MODULE>")
        ]
        for (name, xml) in modules {
            let directory = root.appendingPathComponent(name)
            try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
            try Data(xml.utf8).write(to: directory.appendingPathComponent("\(name).mod"))
        }

        let registry = try ModuleCatalog().load(from: root)
        XCTAssertEqual(try registry.loadOrder().map(\.name), ["flfactppal", "flfacturac"])
    }

    func testRejectsDependencyCycle() throws {
        let registry = try ModuleRegistry([
            ModuleManifest(name: "a", dependencies: ["b"]),
            ModuleManifest(name: "b", dependencies: ["a"])
        ])

        XCTAssertThrowsError(try registry.loadOrder()) { error in
            guard case .dependencyCycle = error as? ModuleManifestError else {
                return XCTFail("expected dependency cycle, got \(error)")
            }
        }
    }

    func testIndexesAndReadsModuleResources() throws {
        let root = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: root) }
        let scripts = root.appendingPathComponent("flfactppal/scripts")
        let forms = root.appendingPathComponent("flfactppal/forms")
        try FileManager.default.createDirectory(at: scripts, withIntermediateDirectories: true)
        try FileManager.default.createDirectory(at: forms, withIntermediateDirectories: true)
        try Data("function init() { return 'á'; }".data(using: .isoLatin1)!).write(to: scripts.appendingPathComponent("clientes.qs"))
        try Data("<widget/>".utf8).write(to: forms.appendingPathComponent("clientes.ui"))

        let catalog = try ModuleResourceCatalog(root: root)
        let script = try catalog.resource(module: "flfactppal", kind: .script, name: "clientes")
        XCTAssertEqual(try catalog.contents(of: script), "function init() { return 'á'; }")
        XCTAssertEqual(catalog.allResources(module: "flfactppal", kind: .form).count, 1)
    }

    func testLoadsQSAInDependencyOrder() throws {
        let root = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: root) }
        let parent = root.appendingPathComponent("base")
        let child = root.appendingPathComponent("child")
        try FileManager.default.createDirectory(at: parent, withIntermediateDirectories: true)
        try FileManager.default.createDirectory(at: child, withIntermediateDirectories: true)
        try Data("<MODULE><name>base</name></MODULE>".utf8).write(to: parent.appendingPathComponent("base.mod"))
        try Data("<MODULE><name>child</name><dependencies><dependency>base</dependency></dependencies></MODULE>".utf8)
            .write(to: child.appendingPathComponent("child.mod"))
        try Data("function pub_base() { return 'base'; }".utf8).write(to: parent.appendingPathComponent("base.qs"))
        try Data("function pub_child() { return pub_base() + '-child'; }".utf8).write(to: child.appendingPathComponent("child.qs"))

        let registry = try ModuleCatalog().load(from: root)
        let resources = try ModuleResourceCatalog(root: root)
        let loader = ModuleRuntimeLoader()
        XCTAssertEqual(try loader.load(registry: registry, resources: resources), ["base", "child"])
        XCTAssertEqual(try loader.runtime.call(function: "pub_child") as? String, "base-child")
    }

    func testModuleWorkspacePreparesAndLoadsModules() throws {
        let root = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: root) }
        let module = root.appendingPathComponent("demo")
        try FileManager.default.createDirectory(at: module, withIntermediateDirectories: true)
        try Data("<MODULE><name>demo</name></MODULE>".utf8).write(to: module.appendingPathComponent("demo.mod"))
        try Data("function pub_demo() { return 'ok'; }".utf8).write(to: module.appendingPathComponent("demo.qs"))

        let workspace = ModuleWorkspace(root: root)
        let loader = ModuleRuntimeLoader()
        XCTAssertEqual(try workspace.load(using: loader), ["demo"])
        XCTAssertEqual(try loader.runtime.call(function: "pub_demo") as? String, "ok")
    }

    func testExecutesQSAStyleFunction() throws {
        let runtime = QSAScriptRuntime()
        try runtime.evaluate("function pub_saludo(nombre) { return 'Hola ' + nombre; }")

        let value = try runtime.call(function: "pub_saludo", arguments: ["cliente"])
        XCTAssertEqual(value as? String, "Hola cliente")
    }

    func testReportsMissingQSAFunction() throws {
        let runtime = QSAScriptRuntime()

        XCTAssertThrowsError(try runtime.call(function: "noExiste")) { error in
            XCTAssertEqual(error as? QSAScriptError, .functionNotFound("noExiste"))
        }
    }

    func testQSAUtilBridgeExposesTranslateAndSQLSelect() throws {
        let runtime = QSAScriptRuntime()
        let host = InMemoryQSAHostBridge(values: ["clientes.nombre": "Cliente API"])
        runtime.install(hostBridge: host)
        try runtime.evaluate("function leer() { return util.sqlSelect('clientes', 'nombre', \"codcliente='000001'\"); }")

        let value = try runtime.call(function: "leer")
        XCTAssertEqual(value as? String, "Cliente API")
    }

    func testQSAUtilBridgeExposesNumericAndDateHelpers() throws {
        let runtime = QSAScriptRuntime()
        runtime.install(hostBridge: InMemoryQSAHostBridge())
        try runtime.evaluate("function helpers() { return util.roundFieldValue('12.345', 2) + '|' + util.dateAMDtoDMA('2026-11-13') + '|' + util.addDays('2026-11-13', 2); }")

        XCTAssertEqual(try runtime.call(function: "helpers") as? String, "12.35|13/11/2026|2026-11-15")
    }

    func testQSAMessageBoxBridgeCapturesSeverity() throws {
        let runtime = QSAScriptRuntime()
        let host = InMemoryQSAHostBridge()
        runtime.install(hostBridge: host)
        try runtime.evaluate("function avisar() { MessageBox.warning('Aviso'); MessageBox.information('Info'); MessageBox.critical('Error'); return 'ok'; }")

        XCTAssertEqual(try runtime.call(function: "avisar") as? String, "ok")
        XCTAssertEqual(host.messages.map { $0.severity }, ["warning", "information", "critical"])
        XCTAssertEqual(host.messages.map { $0.message }, ["Aviso", "Info", "Error"])
    }

    func testQSAFLSQLCursorReadsAndUpdatesRecords() throws {
        let store = InMemoryQSARecordStore(tables: [
            "clientes": [["codcliente": "000001", "nombre": "Cliente Uno"]]
        ])
        let runtime = QSAScriptRuntime()
        runtime.installCursorBridge(store: store)
        try runtime.evaluate("function cambiar() { var c = new FLSqlCursor('clientes'); c.select(\"codcliente = '000001'\"); if (c.first()) { c.setValueBuffer('Cliente Dos', 'nombre'); c.update(); return c.valueBuffer('nombre'); } return ''; }")

        XCTAssertEqual(try runtime.call(function: "cambiar") as? String, "Cliente Dos")
        XCTAssertEqual(store.records(in: "clientes").first?["nombre"], "Cliente Dos")
    }

    func testQSAFLSQLQueryBuildsAndReadsResults() throws {
        let store = InMemoryQSARecordStore(tables: [
            "clientes": [
                ["codcliente": "000001", "nombre": "Cliente Uno"],
                ["codcliente": "000002", "nombre": "Cliente Dos"]
            ]
        ])
        let runtime = QSAScriptRuntime()
        runtime.installQueryBridge(store: store)
        try runtime.evaluate("function consultar() { var q = new FLSqlQuery(); q.setTablesList('clientes'); q.setSelect('codcliente,nombre'); q.setWhere(\"codcliente = '000002'\"); q.exec(); if (q.next()) return q.value('nombre') + '|' + q.sql(); return ''; }")

        XCTAssertEqual(try runtime.call(function: "consultar") as? String, "Cliente Dos|SELECT codcliente,nombre FROM clientes WHERE codcliente = '000002'")
    }

    func testQSAFLSQLCursorTransactionInsertAndRollback() throws {
        let store = InMemoryQSARecordStore(tables: ["clientes": []])
        let runtime = QSAScriptRuntime()
        runtime.installCursorBridge(store: store)
        try runtime.evaluate("function insertar() { var c = new FLSqlCursor('clientes'); c.transaction(); c.setModeAccess('insert'); c.setValueBuffer('000003', 'codcliente'); c.setValueBuffer('Cliente Tres', 'nombre'); c.commitBuffer(); c.rollback(); return c.size ? 'ok' : 'ok'; }")

        _ = try runtime.call(function: "insertar")
        XCTAssertTrue(store.records(in: "clientes").isEmpty)
    }

    func testQSAFLSQLCursorTransactionInsertAndCommit() throws {
        let store = InMemoryQSARecordStore(tables: ["clientes": []])
        let runtime = QSAScriptRuntime()
        runtime.installCursorBridge(store: store)
        try runtime.evaluate("function insertar() { var c = new FLSqlCursor('clientes'); c.transaction(); c.setModeAccess('insert'); c.setValueBuffer('000004', 'codcliente'); c.setValueBuffer('Cliente Cuatro', 'nombre'); c.commitBuffer(); c.commit(); return 'ok'; }")

        _ = try runtime.call(function: "insertar")
        XCTAssertEqual(store.records(in: "clientes").first?["codcliente"], "000004")
    }
}

final class CustomerTests: XCTestCase {
    func testValidCustomerUsesLegacyPrimaryKeyAsIdentity() throws {
        let customer = Customer(codcliente: "000123", nombre: "Cliente Uno", cifnif: "B12345678", codserie: "A")

        XCTAssertEqual(customer.id, "000123")
        try customer.validate()
    }

    func testRejectsMissingRequiredCustomerFields() {
        let customer = Customer(codcliente: "", nombre: "", cifnif: "", codserie: "")

        XCTAssertThrowsError(try customer.validate()) { error in
            XCTAssertEqual(error as? CustomerValidationError, .empty(field: "codcliente"))
        }
    }

    func testRejectsOverlongLegacyCode() {
        let customer = Customer(codcliente: "1234567", nombre: "Cliente", cifnif: "B123", codserie: "A")

        XCTAssertThrowsError(try customer.validate()) { error in
            XCTAssertEqual(error as? CustomerValidationError, .tooLong(field: "codcliente", maximum: 6))
        }
    }

    func testRepositorySearchAndSave() async throws {
        let repository = InMemoryCustomerRepository(customers: [
            Customer(codcliente: "000001", nombre: "Almacenes Norte", cifnif: "B1", codserie: "A"),
            Customer(codcliente: "000002", nombre: "Taller Sur", cifnif: "B2", codserie: "A")
        ])

        let northResults = try await repository.search(text: "norte")
        XCTAssertEqual(northResults.map(\.codcliente), ["000001"])
        try await repository.save(Customer(codcliente: "000003", nombre: "Cliente Nuevo", cifnif: "B3", codserie: "A"))
        let allResults = try await repository.search(text: "")
        XCTAssertEqual(allResults.count, 3)
    }

    func testRemoteRepositorySearchAndSave() async throws {
        let responseCustomer = Customer(codcliente: "000010", nombre: "Cliente API", cifnif: "B10", codserie: "A")
        let responseData = try JSONEncoder().encode([responseCustomer])
        let configuration = URLSessionConfiguration.ephemeral
        configuration.protocolClasses = [MockURLProtocol.self]
        MockURLProtocol.handler = { request in
            XCTAssertEqual(request.url?.path, "/api/customers")
            XCTAssertEqual(request.httpMethod, "GET")
            XCTAssertEqual(request.value(forHTTPHeaderField: "Authorization"), "Bearer test-token")
            return (HTTPURLResponse(url: request.url!, statusCode: 200, httpVersion: nil, headerFields: nil)!, responseData)
        }

        let repository = URLSessionCustomerRepository(
            baseURL: URL(string: "https://example.test/api")!,
            session: URLSession(configuration: configuration),
            accessTokenProvider: { "test-token" }
        )
        let results = try await repository.search(text: "api")
        XCTAssertEqual(results, [responseCustomer])

        MockURLProtocol.handler = { request in
            XCTAssertEqual(request.url?.path, "/api/customers/000010")
            XCTAssertEqual(request.httpMethod, "PUT")
            XCTAssertEqual(request.value(forHTTPHeaderField: "Authorization"), "Bearer test-token")
            return (HTTPURLResponse(url: request.url!, statusCode: 204, httpVersion: nil, headerFields: nil)!, Data())
        }
        try await repository.save(responseCustomer)
    }

    func testRemoteRepositoryReportsHTTPFailure() async throws {
        let configuration = URLSessionConfiguration.ephemeral
        configuration.protocolClasses = [MockURLProtocol.self]
        MockURLProtocol.handler = { request in
            (HTTPURLResponse(url: request.url!, statusCode: 503, httpVersion: nil, headerFields: nil)!, Data())
        }
        let repository = URLSessionCustomerRepository(
            baseURL: URL(string: "https://example.test/api")!,
            session: URLSession(configuration: configuration)
        )

        do {
            _ = try await repository.search(text: "")
            XCTFail("expected HTTP failure")
        } catch {
            XCTAssertEqual(error as? RemoteRepositoryError, .httpStatus(503))
        }
    }

    func testStoredTokenProviderReadsTokenFromStore() throws {
        let store = TestTokenStore(token: "stored-token")
        let provider = StoredTokenProvider(store: store)

        XCTAssertEqual(try provider.token(), "stored-token")
    }

    func testAuthenticationStoresReturnedToken() async throws {
        let configuration = URLSessionConfiguration.ephemeral
        configuration.protocolClasses = [MockURLProtocol.self]
        let store = TestTokenStore(token: nil)
        let response = AuthSession(accessToken: "jwt-token")
        let responseData = try JSONEncoder().encode(response)
        MockURLProtocol.handler = { request in
            XCTAssertEqual(request.url?.path, "/api/auth/login")
            XCTAssertEqual(request.httpMethod, "POST")
            return (HTTPURLResponse(url: request.url!, statusCode: 200, httpVersion: nil, headerFields: nil)!, responseData)
        }

        let service = URLSessionAuthenticationService(
            baseURL: URL(string: "https://example.test/api")!,
            session: URLSession(configuration: configuration),
            tokenStore: store
        )
        let session = try await service.login(LoginCredentials(username: "b0n0", password: "secret"))

        XCTAssertEqual(session.accessToken, "jwt-token")
        XCTAssertEqual(store.token, "jwt-token")
    }

    func testAuthenticationPropagatesUnauthorizedStatus() async throws {
        let configuration = URLSessionConfiguration.ephemeral
        configuration.protocolClasses = [MockURLProtocol.self]
        MockURLProtocol.handler = { request in
            (HTTPURLResponse(url: request.url!, statusCode: 401, httpVersion: nil, headerFields: nil)!, Data())
        }
        let service = URLSessionAuthenticationService(
            baseURL: URL(string: "https://example.test/api")!,
            session: URLSession(configuration: configuration),
            tokenStore: TestTokenStore(token: nil)
        )

        do {
            _ = try await service.login(LoginCredentials(username: "bad", password: "bad"))
            XCTFail("expected unauthorized")
        } catch {
            XCTAssertEqual(error as? AuthenticationError, .httpStatus(401))
        }
    }
}

private final class MockURLProtocol: URLProtocol {
    static var handler: ((URLRequest) -> (HTTPURLResponse, Data))?

    override class func canInit(with request: URLRequest) -> Bool { true }
    override class func canonicalRequest(for request: URLRequest) -> URLRequest { request }

    override func startLoading() {
        guard let handler = Self.handler, let client else { return }
        let (response, data) = handler(request)
        client.urlProtocol(self, didReceive: response, cacheStoragePolicy: .notAllowed)
        client.urlProtocol(self, didLoad: data)
        client.urlProtocolDidFinishLoading(self)
    }

    override func stopLoading() {}
}

private final class TestTokenStore: AccessTokenStore, @unchecked Sendable {
    var token: String?

    init(token: String?) {
        self.token = token
    }

    func read() throws -> String? { token }
    func save(_ token: String) throws { self.token = token }
    func delete() throws { token = nil }
}
