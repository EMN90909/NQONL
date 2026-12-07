const std = @import("std");
const c = @cImport({ @cInclude("nqonl.h"); });
pub fn main() !void {
    const s = "name=demo version=1.0 private=true";
    var err: c.nqonl_error = .{ .code = 0, .byte = 0 };
    if (c.nqonl_validate(s.ptr, s.len, &err) != 0) return error.Fail;
    std.debug.print("ZIG_NQONL_OK\n", .{});
}
