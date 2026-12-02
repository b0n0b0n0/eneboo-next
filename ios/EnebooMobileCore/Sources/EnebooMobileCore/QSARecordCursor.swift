import Foundation
import JavaScriptCore

public protocol QSARecordStore: AnyObject {
    func records(in table: String) -> [[String: String]]
    func replace(records: [[String: String]], in table: String)
    func beginTransaction()
    func commitTransaction()
    func rollbackTransaction()
}

public final class InMemoryQSARecordStore: QSARecordStore, @unchecked Sendable {
    private var tables: [String: [[String: String]]]
    private var transactionSnapshot: [String: [[String: String]]]?

    public init(tables: [String: [[String: String]]] = [:]) {
        self.tables = tables
    }

    public func records(in table: String) -> [[String: String]] { tables[table] ?? [] }

    public func replace(records: [[String: String]], in table: String) {
        tables[table] = records
    }

    public func beginTransaction() {
        if transactionSnapshot == nil { transactionSnapshot = tables }
    }

    public func commitTransaction() { transactionSnapshot = nil }

    public func rollbackTransaction() {
        if let transactionSnapshot { tables = transactionSnapshot }
        transactionSnapshot = nil
    }
}

public final class QSARecordCursor: @unchecked Sendable {
    private let table: String
    private let store: QSARecordStore
    private var selected: [[String: String]] = []
    private var selectedIndices: [Int] = []
    private var position = -1
    private var pending: [String: String] = [:]
    private var mode = "browse"

    public init(table: String, store: QSARecordStore) {
        self.table = table
        self.store = store
    }

    @discardableResult
    public func select(_ whereClause: String? = nil) -> Bool {
        let records = store.records(in: table)
        let matchingRecords = records.enumerated().filter { item in
            self.matches(item.element, whereClause: whereClause)
        }
        selectedIndices = matchingRecords.map { $0.offset }
        selected = matchingRecords.map { $0.element }
        position = -1
        return true
    }

    public func first() -> Bool {
        guard !selected.isEmpty else { position = -1; return false }
        position = 0
        return true
    }

    public func next() -> Bool {
        guard position + 1 < selected.count else { position = selected.count; return false }
        position += 1
        return true
    }

    public func valueBuffer(_ field: String) -> String? {
        if mode == "insert" { return pending[field] }
        guard selected.indices.contains(position) else { return nil }
        return selected[position][field]
    }

    public func setValueBuffer(_ value: String, field: String) {
        if mode == "insert" { pending[field] = value; return }
        guard selected.indices.contains(position) else { return }
        selected[position][field] = value
    }

    public func update() {
        guard selected.indices.contains(position) else { return }
        var all = store.records(in: table)
        if let originalIndex = selectedIndices[safe: position] {
            all[originalIndex] = selected[position]
            store.replace(records: all, in: table)
        }
    }

    public func setModeAccess(_ value: String) {
        mode = value.lowercased()
        if mode == "insert" { pending = [:] }
    }

    public func commitBuffer() {
        if mode == "insert" {
            var all = store.records(in: table)
            all.append(pending)
            store.replace(records: all, in: table)
            mode = "browse"
            select(nil)
            _ = first()
        } else {
            update()
        }
    }

    public func transaction() { store.beginTransaction() }
    public func commit() { store.commitTransaction() }
    public func rollback() { store.rollbackTransaction(); select(nil) }

    public func delete() {
        guard let originalIndex = selectedIndices[safe: position] else { return }
        var all = store.records(in: table)
        guard all.indices.contains(originalIndex) else { return }
        all.remove(at: originalIndex)
        store.replace(records: all, in: table)
        select(nil)
    }

    private func matches(_ record: [String: String], whereClause: String?) -> Bool {
        guard let whereClause, !whereClause.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty else { return true }
        return whereClause.components(separatedBy: " AND ").allSatisfy { expression in
            let parts = expression.components(separatedBy: "=").map { $0.trimmingCharacters(in: .whitespacesAndNewlines.union(["'"])) }
            guard parts.count == 2 else { return false }
            return record[parts[0]] == parts[1]
        }
    }
}

private extension Array {
    subscript(safe index: Index) -> Element? {
        indices.contains(index) ? self[index] : nil
    }
}

public extension QSAScriptRuntime {
    func installCursorBridge(store: QSARecordStore) {
        let context = javascriptContext
        let constructor: @convention(block) (String) -> JSValue = { table in
            let cursor = QSARecordCursor(table: table, store: store)
            let object = JSValue(newObjectIn: context)!
            let select: @convention(block) (String?) -> Bool = { cursor.select($0) }
            let first: @convention(block) () -> Bool = { cursor.first() }
            let next: @convention(block) () -> Bool = { cursor.next() }
            let valueBuffer: @convention(block) (String) -> Any? = { cursor.valueBuffer($0) }
            let setValueBuffer: @convention(block) (String, String) -> Void = { value, field in cursor.setValueBuffer(value, field: field) }
            let update: @convention(block) () -> Void = { cursor.update() }
            let setModeAccess: @convention(block) (String) -> Void = { cursor.setModeAccess($0) }
            let commitBuffer: @convention(block) () -> Void = { cursor.commitBuffer() }
            let transaction: @convention(block) () -> Void = { cursor.transaction() }
            let commit: @convention(block) () -> Void = { cursor.commit() }
            let rollback: @convention(block) () -> Void = { cursor.rollback() }
            let delete: @convention(block) () -> Void = { cursor.delete() }
            object.setObject(select, forKeyedSubscript: "select" as NSString)
            object.setObject(first, forKeyedSubscript: "first" as NSString)
            object.setObject(next, forKeyedSubscript: "next" as NSString)
            object.setObject(valueBuffer, forKeyedSubscript: "valueBuffer" as NSString)
            object.setObject(setValueBuffer, forKeyedSubscript: "setValueBuffer" as NSString)
            object.setObject(update, forKeyedSubscript: "update" as NSString)
            object.setObject(setModeAccess, forKeyedSubscript: "setModeAccess" as NSString)
            object.setObject(commitBuffer, forKeyedSubscript: "commitBuffer" as NSString)
            object.setObject(transaction, forKeyedSubscript: "transaction" as NSString)
            object.setObject(commit, forKeyedSubscript: "commit" as NSString)
            object.setObject(rollback, forKeyedSubscript: "rollback" as NSString)
            object.setObject(delete, forKeyedSubscript: "delete" as NSString)
            return object
        }
        context.setObject(constructor, forKeyedSubscript: "FLSqlCursor" as NSString)
    }
}
