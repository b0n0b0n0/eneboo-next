import Foundation
import JavaScriptCore

public enum QSAScriptError: Error, Equatable {
    case evaluationFailed(String)
    case functionNotFound(String)
    case functionFailed(String)
}

/// Minimal JavaScript/QSA execution boundary.
/// Qt/QSA objects are deliberately injected by the host instead of being
/// exposed implicitly, which keeps the mobile runtime auditable.
public final class QSAScriptRuntime: @unchecked Sendable {
    private let context: JSContext

    var javascriptContext: JSContext { context }

    public init() {
        context = JSContext()!
        context.exceptionHandler = { [weak context] _, exception in
            context?.setObject(exception, forKeyedSubscript: "__eneboo_last_exception" as NSString)
        }
    }

    public func setGlobal(_ value: Any?, named name: String) {
        context.setObject(value, forKeyedSubscript: name as NSString)
    }

    public func evaluate(_ source: String, sourceURL: URL? = nil) throws {
        context.evaluateScript(source, withSourceURL: sourceURL)
        if let exception = context.objectForKeyedSubscript("__eneboo_last_exception"), !exception.isUndefined {
            context.setObject(nil, forKeyedSubscript: "__eneboo_last_exception" as NSString)
            throw QSAScriptError.evaluationFailed(exception.toString() ?? "Unknown QSA error")
        }
    }

    public func call(function name: String, arguments: [Any] = []) throws -> Any? {
        guard let function = context.objectForKeyedSubscript(name), !function.isUndefined else {
            throw QSAScriptError.functionNotFound(name)
        }
        let result = function.call(withArguments: arguments)
        if let exception = context.objectForKeyedSubscript("__eneboo_last_exception"), !exception.isUndefined {
            context.setObject(nil, forKeyedSubscript: "__eneboo_last_exception" as NSString)
            throw QSAScriptError.functionFailed(exception.toString() ?? "Unknown QSA error")
        }
        return result?.toObject()
    }
}
