import Foundation
guard validateNqonl("name=demo version=1.0 private=true") else { exit(1) }
print("SWIFT_NQONL_OK")
