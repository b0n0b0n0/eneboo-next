import Foundation

public enum ModuleResourceKind: String, Sendable {
    case script = "qs"
    case form = "ui"
    case metadata = "mtd"
}

public struct ModuleResource: Equatable, Sendable {
    public let module: String
    public let name: String
    public let kind: ModuleResourceKind
    public let url: URL

    public init(module: String, name: String, kind: ModuleResourceKind, url: URL) {
        self.module = module
        self.name = name
        self.kind = kind
        self.url = url
    }
}

public enum ModuleResourceError: Error, Equatable {
    case unsupportedExtension(String)
    case missingResource(module: String, kind: ModuleResourceKind, name: String)
    case unreadableResource(URL)
}

public struct ModuleResourceCatalog {
    private let resources: [ModuleResource]

    public init(root: URL) throws {
        var indexed: [ModuleResource] = []
        let fileManager = FileManager.default
        let moduleDirectories = try fileManager.contentsOfDirectory(at: root, includingPropertiesForKeys: [.isDirectoryKey], options: [.skipsHiddenFiles])
            .filter { (try? $0.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) == true }

        for moduleDirectory in moduleDirectories {
            let files = fileManager.enumerator(at: moduleDirectory, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles])?.compactMap { $0 as? URL } ?? []
            for file in files where ["qs", "ui", "mtd"].contains(file.pathExtension.lowercased()) {
                guard let kind = ModuleResourceKind(rawValue: file.pathExtension.lowercased()) else { continue }
                indexed.append(ModuleResource(module: moduleDirectory.lastPathComponent, name: file.deletingPathExtension().lastPathComponent, kind: kind, url: file))
            }
        }
        self.resources = indexed.sorted { ($0.module, $0.kind.rawValue, $0.name) < ($1.module, $1.kind.rawValue, $1.name) }
    }

    public func resource(module: String, kind: ModuleResourceKind, name: String) throws -> ModuleResource {
        guard let resource = resources.first(where: { $0.module == module && $0.kind == kind && $0.name == name }) else {
            throw ModuleResourceError.missingResource(module: module, kind: kind, name: name)
        }
        return resource
    }

    public func contents(of resource: ModuleResource) throws -> String {
        let data = try Data(contentsOf: resource.url)
        if let utf8 = String(data: data, encoding: .utf8) { return utf8 }
        if let legacy = String(data: data, encoding: .isoLatin1) { return legacy }
        throw ModuleResourceError.unreadableResource(resource.url)
    }

    public func allResources(module: String, kind: ModuleResourceKind) -> [ModuleResource] {
        resources.filter { $0.module == module && $0.kind == kind }
    }
}
