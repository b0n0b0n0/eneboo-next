import Foundation

public enum ModuleWorkspaceError: Error, Equatable {
    case unableToCreateRoot(String)
}

/// Persistent module directory used by the iOS app.
/// A module importer can copy legacy module folders into this directory.
public final class ModuleWorkspace {
    public let root: URL
    private let fileManager: FileManager

    public init(root: URL? = nil, fileManager: FileManager = .default) {
        self.fileManager = fileManager
        self.root = root ?? fileManager.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("Eneboo", isDirectory: true)
            .appendingPathComponent("Modules", isDirectory: true)
    }

    public func prepare() throws {
        do {
            try fileManager.createDirectory(at: root, withIntermediateDirectories: true)
        } catch {
            throw ModuleWorkspaceError.unableToCreateRoot(error.localizedDescription)
        }
    }

    public func catalog() throws -> (registry: ModuleRegistry, resources: ModuleResourceCatalog) {
        try prepare()
        let registry = try ModuleCatalog().load(from: root)
        return (registry, try ModuleResourceCatalog(root: root))
    }

    @discardableResult
    public func load(using loader: ModuleRuntimeLoader = ModuleRuntimeLoader()) throws -> [String] {
        let loaded = try catalog()
        return try loader.load(registry: loaded.registry, resources: loaded.resources)
    }
}
