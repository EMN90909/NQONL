const LIB = joinpath(@__DIR__, "..", "..", "build", "libnqonl.so")
@assert ccall((:nqonl_abi_version, LIB), UInt32, ()) == 1
println("JULIA_NQONL_OK")
