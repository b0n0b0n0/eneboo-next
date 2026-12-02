import Foundation
import JavaScriptCore

public protocol QSAHostBridge: AnyObject {
    func translate(_ text: String, context: String?) -> String
    func sqlSelect(table: String, field: String, whereClause: String?) -> String?
    func roundFieldValue(_ value: String, decimals: Int) -> String
    func dateAMDtoDMA(_ value: String) -> String
    func addDays(_ value: String, days: Int) -> String
    func presentMessage(_ message: String, severity: String)
}

public extension QSAHostBridge {
    func roundFieldValue(_ value: String, decimals: Int) -> String { value }
    func dateAMDtoDMA(_ value: String) -> String { value }
    func addDays(_ value: String, days: Int) -> String { value }
    func presentMessage(_ message: String, severity: String) {}
}

public final class InMemoryQSAHostBridge: QSAHostBridge, @unchecked Sendable {
    private var values: [String: String]
    public private(set) var messages: [(severity: String, message: String)] = []

    public init(values: [String: String] = [:]) {
        self.values = values
    }

    public func translate(_ text: String, context: String?) -> String { text }

    public func sqlSelect(table: String, field: String, whereClause: String?) -> String? {
        values["\(table).\(field)"]
    }

    public func roundFieldValue(_ value: String, decimals: Int) -> String {
        guard let number = Decimal(string: value), decimals >= 0 else { return value }
        var rounded = Decimal()
        var source = number
        NSDecimalRound(&rounded, &source, decimals, .plain)
        return NSDecimalNumber(decimal: rounded).stringValue
    }

    public func dateAMDtoDMA(_ value: String) -> String {
        let parser = DateFormatter()
        parser.locale = Locale(identifier: "en_US_POSIX")
        parser.dateFormat = "yyyy-MM-dd"
        guard let date = parser.date(from: value) else { return value }
        parser.dateFormat = "dd/MM/yyyy"
        return parser.string(from: date)
    }

    public func addDays(_ value: String, days: Int) -> String {
        let parser = DateFormatter()
        parser.locale = Locale(identifier: "en_US_POSIX")
        parser.dateFormat = "yyyy-MM-dd"
        guard let date = parser.date(from: value), let result = Calendar(identifier: .gregorian).date(byAdding: .day, value: days, to: date) else { return value }
        return parser.string(from: result)
    }

    public func presentMessage(_ message: String, severity: String) {
        messages.append((severity: severity, message: message))
    }
}

public extension QSAScriptRuntime {
    func install(hostBridge: QSAHostBridge) {
        let util = contextObject(named: "util")
        let translate: @convention(block) (String, String?) -> String = { text, context in
            hostBridge.translate(text, context: context)
        }
        let sqlSelect: @convention(block) (String, String, String?) -> Any? = { table, field, whereClause in
            hostBridge.sqlSelect(table: table, field: field, whereClause: whereClause)
        }
        let roundFieldValue: @convention(block) (String, Int) -> String = { value, decimals in
            hostBridge.roundFieldValue(value, decimals: decimals)
        }
        let dateAMDtoDMA: @convention(block) (String) -> String = { hostBridge.dateAMDtoDMA($0) }
        let addDays: @convention(block) (String, Int) -> String = { value, days in hostBridge.addDays(value, days: days) }
        util.setObject(translate, forKeyedSubscript: "translate" as NSString)
        util.setObject(sqlSelect, forKeyedSubscript: "sqlSelect" as NSString)
        util.setObject(roundFieldValue, forKeyedSubscript: "roundFieldValue" as NSString)
        util.setObject(dateAMDtoDMA, forKeyedSubscript: "dateAMDtoDMA" as NSString)
        util.setObject(addDays, forKeyedSubscript: "addDays" as NSString)
        javascriptContext.setObject(util, forKeyedSubscript: "util" as NSString)

        let messageBox = JSValue(newObjectIn: javascriptContext)!
        let warning: @convention(block) (String) -> Int = { hostBridge.presentMessage($0, severity: "warning"); return 0 }
        let information: @convention(block) (String) -> Int = { hostBridge.presentMessage($0, severity: "information"); return 0 }
        let critical: @convention(block) (String) -> Int = { hostBridge.presentMessage($0, severity: "critical"); return 0 }
        messageBox.setObject(warning, forKeyedSubscript: "warning" as NSString)
        messageBox.setObject(information, forKeyedSubscript: "information" as NSString)
        messageBox.setObject(critical, forKeyedSubscript: "critical" as NSString)
        javascriptContext.setObject(messageBox, forKeyedSubscript: "MessageBox" as NSString)
    }
}

private extension QSAScriptRuntime {
    func contextObject(named name: String) -> JSValue {
        if let existing = javascriptContext.objectForKeyedSubscript(name), !existing.isUndefined {
            return existing
        }
        let object = JSValue(newObjectIn: javascriptContext)
        javascriptContext.setObject(object, forKeyedSubscript: name as NSString)
        return object!
    }
}
