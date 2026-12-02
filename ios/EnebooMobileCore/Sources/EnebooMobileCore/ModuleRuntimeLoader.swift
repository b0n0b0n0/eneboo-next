import Foundation

public enum ModuleRuntimeLoaderError: Error, Equatable {
    case moduleNotRegistered(String)
    case scriptEvaluationFailed(module: String, script: String, message: String)
}

/// Loads QSA source in the dependency order declared by the legacy module manifests.
/// The host is responsible for installing the database/UI bridges before loading.
public final class ModuleRuntimeLoader: @unchecked Sendable {
    public let runtime: QSAScriptRuntime
    public private(set) var loadedModules: [String] = []

    public init(runtime: QSAScriptRuntime = QSAScriptRuntime()) {
        self.runtime = runtime
    }

    @discardableResult
    public func load(registry: ModuleRegistry, resources: ModuleResourceCatalog) throws -> [String] {
        let order = try registry.loadOrder()
        for manifest in order {
            guard registry.modules[manifest.name] != nil else {
                throw ModuleRuntimeLoaderError.moduleNotRegistered(manifest.name)
            }
            for script in resources.allResources(module: manifest.name, kind: .script) {
                do {
                    try runtime.evaluate(resources.contents(of: script), sourceURL: script.url)
                } catch let error as QSAScriptError {
                    throw ModuleRuntimeLoaderError.scriptEvaluationFailed(
                        module: manifest.name,
                        script: script.name,
                        message: String(describing: error)
                    )
                }
            }
            if !loadedModules.contains(manifest.name) {
                loadedModules.append(manifest.name)
            }
        }
        return loadedModules
    }
}
