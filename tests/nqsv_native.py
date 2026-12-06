# SPDX-License-Identifier: Apache-2.0
import json, pathlib, struct, subprocess, sys, tempfile
exe=str(pathlib.Path(sys.argv[1]).resolve())
def decode(kind,path):
    return [json.loads(x) for x in subprocess.check_output([exe,kind,str(path)]).splitlines()]
with tempfile.TemporaryDirectory() as d:
    p=pathlib.Path(d)/'typed.nqsv'
    p.write_text('@schema id:u32 name:str active:bool country:str score:f32?\\n@delta id\\n@dict country Kenya Uganda\\n@inherit country\\n@default active 1\\n1 James ~ $0 null\\n~+1 John 0 ~ 1.25\\n@block\\n10 Mary ~ $1 2.5\\n~+2 Jane 1 ~ null\\n'.replace('\\n','\n'))
    expected=[dict(id=1,name='James',active=True,country='Kenya',score=None),dict(id=2,name='John',active=False,country='Kenya',score=1.25),dict(id=10,name='Mary',active=True,country='Uganda',score=2.5),dict(id=12,name='Jane',active=True,country='Uganda',score=None)]
    assert decode('nqsv-to-jsonl',p)==expected
    p.write_text('@schema id:u8\n@delta id\n1\n~+255\n')
    assert subprocess.run([exe,'nqsv-to-jsonl',str(p)],capture_output=True).returncode!=0
    p.write_text('id name active\n1 "Noqeri AI" true\n2 "true" false\n')
    assert decode('nqsv-to-jsonl',p)==[dict(id=1,name='Noqeri AI',active=True),dict(id=2,name='true',active=False)]
    schema=[dict(name='id',type='u32'),dict(name='name',type='str'),dict(name='active',type='bool'),dict(name='score',type='f32',nullable=True)]
    s=json.dumps(schema,separators=(',',':')).encode()
    payload=struct.pack('<III',2,1,2)+struct.pack('<I',1)+b'A'+struct.pack('<I',2)+b'BC'+b'\x01'+b'\x02'+struct.pack('<ff',0,1.25)
    f=pathlib.Path(d)/'data.nqsvb'
    f.write_bytes(b'NQSVB001'+struct.pack('<I',len(s))+s+struct.pack('<I',len(payload))+payload)
    assert decode('nqsvb-to-jsonl',f)==[dict(id=1,name='A',active=True,score=None),dict(id=2,name='BC',active=False,score=1.25)]
    data=pathlib.Path(d)/'source.nqonl'
    data.write_text('id=1 name=A active=true score=null\nid=2 name=BC active=false score=1.25\n')
    schema_file=pathlib.Path(d)/'schema.json';schema_file.write_bytes(s)
    for kind,rev,ext in [('nqsv-from-nqonl','nqsv-to-jsonl','.nqsv'),('nqsvb-from-nqonl','nqsvb-to-jsonl','.nqsvb')]:
        target=pathlib.Path(d)/('output'+ext)
        target.write_bytes(subprocess.check_output([exe,kind,str(data),'--schema',str(schema_file)]))
        assert decode(rev,target)==[dict(id=1,name='A',active=True,score=None),dict(id=2,name='BC',active=False,score=1.25)]
    f.write_bytes(f.read_bytes()[:-1])
    assert subprocess.run([exe,'nqsvb-to-jsonl',str(f)],capture_output=True).returncode!=0
print('typed and packed NQSV decoding passed')
