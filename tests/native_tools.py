# SPDX-License-Identifier: Apache-2.0
import json,pathlib,subprocess,tempfile,sys
exe=str(pathlib.Path(sys.argv[1]).resolve())
def run(*args):
    return subprocess.check_output([exe,*map(str,args)])
with tempfile.TemporaryDirectory() as d:
    p=pathlib.Path(d)
    s=p/'sample.nqonl';s.write_bytes(b'id=1 name=Noqeri\r\nid=2 name="Noqeri AI"')
    schema=p/'schema.json';schema.write_text('{"type":"object","required":["id","name"],"properties":{"id":{"type":"integer"},"name":{"type":"string"}},"additionalProperties":false}')
    run('validate',s,'--schema',schema)
    s.write_text('id=1 name=Noqeri tags=[a b]\n')
    nested=p/'nested.json';nested.write_text('{"type":"object","properties":{"tags":{"type":"array","items":{"type":"string"}}},"required":["tags"]}')
    run('validate',s,'--schema',nested)
    s.write_bytes(b'id=1 name=Noqeri\r\nid=2 name="Noqeri AI"')
    ix=p/'index';ix.write_bytes(run('index',s))
    run('verify-index',s,ix)
    assert run('get',s,ix,1)==b'id=2 name="Noqeri AI"\n'
    s.write_bytes(b'id=3 name=Noqeri\r\nid=2 name="Noqeri AI"')
    assert subprocess.run([exe,'verify-index',str(s),str(ix)],capture_output=True).returncode!=0
    s.write_text('id=no name=Noqeri\n')
    assert subprocess.run([exe,'validate',str(s),'--schema',str(schema)],capture_output=True).returncode!=0
    c=p/'data.csv';c.write_text('name,text\r\n"A,B","x""y"\r\nC,"line1\nline2"\r\n')
    t=p/'data.nqonl';t.write_bytes(run('csv-from',c))
    cols=p/'columns.json';cols.write_text('["name","text"]')
    assert run('csv-to',t,'--schema',cols)==b'name,text\n"A,B","x""y"\nC,"line1\nline2"\n'
    assert run('tsv-to',t,'--schema',cols)==b'name\ttext\nA,B\t"x""y"\nC\t"line1\nline2"\n'
print('native tools passed')
