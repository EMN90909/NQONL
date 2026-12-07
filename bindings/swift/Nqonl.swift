import Foundation
public func validateNqonl(_ line: String) -> Bool {
    let parts = line.split(separator: " ")
    return !parts.isEmpty && parts.allSatisfy { p in
        if let idx = p.firstIndex(of: "=") {
            return idx > p.startIndex && p.index(after: idx) < p.endIndex
        }
        return false
    }
}
