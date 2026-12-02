import Foundation

public struct ModuleManifest: Equatable, Sendable {
    public let name: String
    public let alias: String?
    public let area: String?
    public let areaName: String?
    public let version: String?
    public let frameworkVersion: String?
    public let icon: String?
    public let entryClass: String?
    public let description: String?
    public let dependencies: [String]

    public init(name: String, alias: String? = nil, area: String? = nil, areaName: String? = nil,
                version: String? = nil, frameworkVersion: String? = nil, icon: String? = nil,
                entryClass: String? = nil, description: String? = nil, dependencies: [String] = []) {
        self.name = name
        self.alias = alias
        self.area = area
        self.areaName = areaName
        self.version = version
        self.frameworkVersion = frameworkVersion
        self.icon = icon
        self.entryClass = entryClass
        self.description = description
        self.dependencies = dependencies
    }
}

public enum ModuleManifestError: Error, Equatable {
    case invalidXML
    case missingName
    case duplicateName
    case dependencyCycle([String])
    case missingDependency(module: String, dependency: String)
}

public final class ModuleManifestParser: NSObject, XMLParserDelegate {
    private var currentElement = ""
    private var currentValue = ""
    private var name = ""
    private var alias: String?
    private var area: String?
    private var areaName: String?
    private var version: String?
    private var frameworkVersion: String?
    private var icon: String?
    private var entryClass: String?
    private var parsedDescription: String?
    private var dependencies: [String] = []
    private var parsingDependency = false

    public override init() {}

    public func parse(data: Data) throws -> ModuleManifest {
        reset()
        let parser = XMLParser(data: data)
        parser.delegate = self
        if !parser.parse(), let legacyText = String(data: data, encoding: .isoLatin1) {
            reset()
            let legacyParser = XMLParser(data: Data(legacyText.utf8))
            legacyParser.delegate = self
            guard legacyParser.parse() else { throw ModuleManifestError.invalidXML }
        }
        guard !name.isEmpty else { throw ModuleManifestError.missingName }
        return ModuleManifest(name: name, alias: alias, area: area, areaName: areaName,
                              version: version, frameworkVersion: frameworkVersion, icon: icon,
                              entryClass: entryClass, description: parsedDescription, dependencies: dependencies)
    }

    public func parse(contentsOf url: URL) throws -> ModuleManifest {
        try parse(data: Data(contentsOf: url))
    }

    public func parser(_ parser: XMLParser, didStartElement elementName: String,
                       namespaceURI: String?, qualifiedName qName: String?, attributes attributeDict: [String: String] = [:]) {
        currentElement = elementName
        currentValue = ""
        parsingDependency = elementName == "dependency"
    }

    public func parser(_ parser: XMLParser, foundCharacters string: String) {
        currentValue += string
    }

    public func parser(_ parser: XMLParser, didEndElement elementName: String,
                       namespaceURI: String?, qualifiedName qName: String?) {
        let value = currentValue.trimmingCharacters(in: .whitespacesAndNewlines)
        switch elementName {
        case "name" where !parsingDependency:
            name = value
        case "alias": alias = value.isEmpty ? nil : value
        case "area": area = value.isEmpty ? nil : value
        case "areaname": areaName = value.isEmpty ? nil : value
        case "version":
            version = value.isEmpty ? nil : value
        case "flversion": frameworkVersion = value.isEmpty ? nil : value
        case "icon": icon = value.isEmpty ? nil : value
        case "entryclass":
            entryClass = value.isEmpty ? nil : value
        case "description": parsedDescription = value.isEmpty ? nil : value
        case "dependency":
            if !value.isEmpty { dependencies.append(value) }
        default:
            break
        }
        currentElement = ""
        currentValue = ""
        parsingDependency = false
    }

    private func reset() {
        currentElement = ""
        currentValue = ""
        name = ""
        alias = nil
        area = nil
        areaName = nil
        version = nil
        frameworkVersion = nil
        icon = nil
        entryClass = nil
        parsedDescription = nil
        dependencies = []
        parsingDependency = false
    }
}

public struct ModuleRegistry: Equatable, Sendable {
    public let modules: [String: ModuleManifest]

    public init(_ manifests: [ModuleManifest]) throws {
        var indexed: [String: ModuleManifest] = [:]
        for manifest in manifests {
            guard indexed[manifest.name] == nil else { throw ModuleManifestError.duplicateName }
            indexed[manifest.name] = manifest
        }
        for manifest in manifests {
            for dependency in manifest.dependencies where indexed[dependency] == nil {
                throw ModuleManifestError.missingDependency(module: manifest.name, dependency: dependency)
            }
        }
        self.modules = indexed
    }

    public func loadOrder() throws -> [ModuleManifest] {
        var result: [ModuleManifest] = []
        var visiting = Set<String>()
        var visited = Set<String>()

        func visit(_ name: String, path: [String]) throws {
            if visited.contains(name) { return }
            if visiting.contains(name) {
                throw ModuleManifestError.dependencyCycle(path + [name])
            }
            visiting.insert(name)
            guard let module = modules[name] else { return }
            for dependency in module.dependencies {
                try visit(dependency, path: path + [name])
            }
            visiting.remove(name)
            visited.insert(name)
            result.append(module)
        }

        for name in modules.keys.sorted() {
            try visit(name, path: [])
        }
        return result
    }
}

public enum ModuleCatalogError: Error, Equatable {
    case rootNotFound
    case resourceReadFailed(String)
}

public struct ModuleCatalog {
    public init() {}

    public func load(from root: URL) throws -> ModuleRegistry {
        var isDirectory: ObjCBool = false
        guard FileManager.default.fileExists(atPath: root.path, isDirectory: &isDirectory), isDirectory.boolValue else {
            throw ModuleCatalogError.rootNotFound
        }

        let directories: [URL]
        do {
            directories = try FileManager.default.contentsOfDirectory(
                at: root,
                includingPropertiesForKeys: [.isDirectoryKey],
                options: [.skipsHiddenFiles]
            ).filter { url in
                (try? url.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) == true
            }
        } catch {
            throw ModuleCatalogError.resourceReadFailed(error.localizedDescription)
        }

        var manifests: [ModuleManifest] = []
        for directory in directories.sorted(by: { $0.lastPathComponent < $1.lastPathComponent }) {
            let candidates = (try? FileManager.default.contentsOfDirectory(at: directory, includingPropertiesForKeys: nil))?.filter {
                $0.pathExtension.lowercased() == "mod"
            } ?? []
            guard let manifestURL = candidates.sorted(by: { $0.lastPathComponent < $1.lastPathComponent }).first else {
                continue
            }
            do {
                manifests.append(try ModuleManifestParser().parse(contentsOf: manifestURL))
            } catch {
                throw ModuleCatalogError.resourceReadFailed(manifestURL.path)
            }
        }
        return try ModuleRegistry(manifests)
    }
}
