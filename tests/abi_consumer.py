# SPDX-License-Identifier: Apache-2.0
"""Public ABI consumer contract; not a substitute for private NQNX training CI."""
import ctypes as c, json, sys
class Error(c.Structure):
    _fields_=[('code',c.c_int32),('byte',c.c_size_t)]
lib=c.CDLL(sys.argv[1])
lib.nqonl_abi_version.restype=c.c_uint32
assert lib.nqonl_abi_version()==1
decode=lib.nqonl_decode_json
decode.argtypes=[c.c_void_p,c.c_size_t,c.c_void_p,c.c_size_t,c.POINTER(c.c_size_t),c.POINTER(Error)]
decode.restype=c.c_int
def record(raw):
    out=c.create_string_buffer(len(raw)*3+16);n=c.c_size_t();e=Error()
    r=decode(c.c_char_p(raw),len(raw),out,len(out),c.byref(n),c.byref(e))
    if r:raise ValueError((r,e.byte))
    return json.loads(out.raw[:n.value])
rows=[record(x) for x in [b'text="hello world" x=1.5 label=cat',b'text=second x=2 label=dog']]
assert [r['text'] for r in rows]==['hello world','second']
assert [r['label'] for r in rows]==['cat','dog']
assert [r['x'] for r in rows]==[1.5,2]
try:record(b'x=1 x=2')
except ValueError:pass
else:raise AssertionError('duplicate key accepted')
print('direct ABI data consumer passed')
