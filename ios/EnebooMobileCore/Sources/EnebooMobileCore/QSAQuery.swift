import Foundation
import JavaScriptCore

public final class QSAQuery: @unchecked Sendable {
    private let store: QSARecordStore
    private var table = ""
    private var fields = ["*"]
    private var whereClause: String?
    private var rows: [[String: String]] = []
    private var position = -1

    public init(store: QSARecordStore) {
        self.store = store
    }

    public func setTablesList(_ value: String) { table = value.split(separator: ",").first.map(String.init) ?? value }
    public func setFrom(_ value: String) { table = value.trimmingCharacters(in: .whitespacesAndNewlines) }
    public func setSelect(_ value: String) {
        fields = value.split(separator: ",").map { $0.trimmingCharacters(in: .whitespacesAndNewlines) }
    }
    public func setWhere(_ value: String) { whereClause = value }

    @discardableResult
    public func exec() -> Bool {
        let cursor = QSARecordCursor(table: table, store: store)
        cursor.select(whereClause)
        var loaded: [[String: String]] = []
        while cursor.next() || (loaded.isEmpty && cursor.first()) {
            var row: [String: String] = [:]
            for field in fields where field != "*" { row[field] = cursor.valueBuffer(field) }
            if fields == ["*"] { row = store.records(in: table)[safe: loaded.count] ?? [:] }
            loaded.append(row)
        }
        rows = loaded
        position = -1
        return true
    }

    public func next() -> Bool {
        guard position + 1 < rows.count else { position = rows.count; return false }
        position += 1
        return true
    }

    public func value(_ field: String) -> String? {
        guard rows.indices.contains(position) else { return nil }
        return rows[position][field]
    }

    public func size() -> Int { rows.count }

    public func sql() -> String {
        "SELECT \(fields.joined(separator: ",")) FROM \(table)" + (whereClause.map { " WHERE \($0)" } ?? "")
    }
}

public extension QSAScriptRuntime {
    func installQueryBridge(store: QSARecordStore) {
        let context = javascriptContext
        let constructor: @convention(block) () -> JSValue = {
            let query = QSAQuery(store: store)
            let object = JSValue(newObjectIn: context)!
            let setTablesList: @convention(block) (String) -> Void = { query.setTablesList($0) }
            let setFrom: @convention(block) (String) -> Void = { query.setFrom($0) }
            let setSelect: @convention(block) (String) -> Void = { query.setSelect($0) }
            let setWhere: @convention(block) (String) -> Void = { query.setWhere($0) }
            let exec: @convention(block) () -> Bool = { query.exec() }
            let next: @convention(block) () -> Bool = { query.next() }
            let value: @convention(block) (String) -> Any? = { query.value($0) }
            let size: @convention(block) () -> Int = { query.size() }
            let sql: @convention(block) () -> String = { query.sql() }
            object.setObject(setTablesList, forKeyedSubscript: "setTablesList" as NSString)
            object.setObject(setFrom, forKeyedSubscript: "setFrom" as NSString)
            object.setObject(setSelect, forKeyedSubscript: "setSelect" as NSString)
            object.setObject(setWhere, forKeyedSubscript: "setWhere" as NSString)
            object.setObject(exec, forKeyedSubscript: "exec" as NSString)
            object.setObject(next, forKeyedSubscript: "next" as NSString)
            object.setObject(value, forKeyedSubscript: "value" as NSString)
            object.setObject(size, forKeyedSubscript: "size" as NSString)
            object.setObject(sql, forKeyedSubscript: "sql" as NSString)
            return object
        }
        context.setObject(constructor, forKeyedSubscript: "FLSqlQuery" as NSString)
    }
}

private extension Array {
    subscript(safe index: Index) -> Element? {
        indices.contains(index) ? self[index] : nil
    }
}
