using System.Runtime.InteropServices;
var data = System.Text.Encoding.UTF8.GetBytes("name=demo version=1.0 private=true");
if (NqonlNative.nqonl_abi_version() != 1 || NqonlNative.nqonl_validate(data, (nuint)data.Length, out _) != 0) Environment.Exit(1);
Console.WriteLine("CSHARP_NQONL_OK");

[StructLayout(LayoutKind.Sequential)] struct NqonlError { public int code; public nuint bytePos; }
static class NqonlNative {
    [DllImport("libnqonl.so")] public static extern uint nqonl_abi_version();
    [DllImport("libnqonl.so")] public static extern int nqonl_validate(byte[] buf, nuint len, out NqonlError err);
}
