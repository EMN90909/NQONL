#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Portable CLI; Python 3 standard library only. Strict NQONL profile."""
import argparse,csv,gzip,hashlib,io,json,os,pathlib,sys,tempfile,time,statistics,platform
from contextlib import contextmanager
from nqonl import *
@contextmanager
def input_stream(path):
    if path=='-':
        yield sys.stdin.buffer;return
    with (gzip.open(path,'rb') if str(path).endswith('.gz') else open(path,'rb')) as f:yield f
@contextmanager
def output_stream(path):
    if path=='-':
        yield sys.stdout.buffer;return
    p=pathlib.Path(path)
    fd,tmp=tempfile.mkstemp(prefix='.'+p.name+'.',dir=p.parent)
    try:
        with os.fdopen(fd,'wb') as f:
            if str(p).endswith('.gz'):
                with gzip.GzipFile(fileobj=f,mode='wb',mtime=0,filename='') as z:yield z
            else:yield f
            f.flush();os.fsync(f.fileno())
        os.replace(tmp,p)
    finally:
        if os.path.exists(tmp):os.unlink(tmp)
def bounded_lines(f):
    while True:
        b=f.readline(MAX_LINE+3)
        if not b:return
        if len(b)>MAX_LINE+2:raise ValueError('line exceeds limit')
        yield b
def scalar_nqsv_rows(f,inherit=False):
    # Scalar NQSV profile uses JSON escapes and quote-sensitive type identity.
    def split(raw):
        s=raw.decode('utf-8')
        if s.endswith('\n'):
            s=s[:-1]
            if s.endswith('\r'):s=s[:-1]
        if not s or s.startswith('\ufeff') or '\n' in s or '\r' in s:raise ValueError('invalid NQSV physical record')
        p=Parser(s,1,0);p.ws();out=[]
        while p.peek():
            v=p.value(0)
            if isinstance(v,(dict,list)):raise ValueError('NQSV supports scalar cells only')
            out.append(v)
            if not p.ws() and p.peek():raise ValueError('missing NQSV cell separator')
        if not out:raise ValueError('blank NQSV row')
        return out
    it=iter(bounded_lines(f))
    h=split(next(it,b''))
    if len(h)>MAX_KEYS or len(h)!=len(set(h)) or any(kind(k)!='string' or not k for k in h):raise ValueError('invalid NQSV header')
    prev=None
    for raw in it:
        row=split(raw)
        if len(row)>len(h):raise ValueError('row width mismatch')
        if len(row)<len(h):
            if not inherit or prev is None:raise ValueError('row width mismatch')
            row+=prev[len(row):]
        prev=list(row)
        yield dict(zip(h,row))
def tabular(f,fmt,inherit=False,typed=False,nqsv_profile='native'):
    if fmt=='nqsv' and nqsv_profile=='scalar':
        yield from scalar_nqsv_rows(f,inherit);return
    if fmt=='nqsv':
        # Strict NQSV text subset: spaces, doubled quotes, optional trailing inheritance.
        def read():
            for b in bounded_lines(f):
                s=b.decode('utf-8').rstrip('\n')
                if s.endswith('\r'):s=s[:-1]
                if not s or s.startswith('\ufeff'):raise ValueError('blank or BOM NQSV line')
                yield next(csv.reader([s],delimiter=' ',skipinitialspace=True,strict=True))
        it=iter(read())
    else:
        # Limit physical lines and total record cells; preserve CSV quoted newlines.
        csv.field_size_limit(MAX_LINE)
        class BudgetedLines:
            def __init__(self):self.it=iter(bounded_lines(f));self.used=0
            def __iter__(self):return self
            def __next__(self):
                b=next(self.it);self.used+=len(b)
                if self.used>MAX_LINE+2:raise ValueError('CSV logical record exceeds limit')
                return b.decode('utf-8')
        source=BudgetedLines()
        def csv_rows():
            for row in csv.reader(source,delimiter=',' if fmt=='csv' else '\t',strict=True):
                source.used=0
                yield row
        it=iter(csv_rows())
    h=next(it,None)
    if not h or len(h)>MAX_KEYS or len(set(h))!=len(h) or any(not x or x.startswith('\ufeff') for x in h):raise ValueError('invalid table header')
    prev=None
    for row in it:
        if not row or len(row)>len(h):raise ValueError('row width mismatch')
        if len(row)<len(h):
            if fmt!='nqsv' or not inherit or prev is None:raise ValueError('row width mismatch')
            row+=prev[len(row):]
        prev=list(row)
        if sum(len(x.encode('utf-8')) for x in row)>MAX_LINE:raise ValueError('row too large')
        yield dict(zip(h,[classify(x) if typed else x for x in row]))
def read_rows(f,fmt,inherit=False,typed=False,nqsv_profile='native'):
    if fmt=='nqonl':yield from records(f)
    elif fmt=='jsonl':
        for b in bounded_lines(f):yield json_record(b.decode('utf-8'))
    else:yield from tabular(f,fmt,inherit,typed,nqsv_profile)
def write_rows(f,rows,fmt,columns=None,nqsv_profile='native'):
    if fmt in ('jsonl','nqonl'):
        for row in rows:
            s=encode_record(row) if fmt=='nqonl' else json_text(row)
            f.write(s.encode('utf-8')+b'\n')
        return
    if not columns or len(columns)!=len(set(columns)):raise ValueError('table export requires explicit unique --columns')
    if fmt=='nqsv' and nqsv_profile=='scalar':
        f.write((' '.join(emit(k) for k in columns)+'\n').encode())
        for r in rows:
            if set(r)!=set(columns) or any(kind(r[k]) in ('array','object') for k in columns):raise ValueError('NQSV scalar export requires matching scalar columns')
            f.write((' '.join(emit(r[k]) for k in columns)+'\n').encode())
        return
    sep={'csv':',','tsv':'\t','nqsv':' '}[fmt]
    def write(row):
        buf=io.StringIO(newline='')
        csv.writer(buf,delimiter=sep,lineterminator='\n',quoting=csv.QUOTE_ALL if fmt=='nqsv' else csv.QUOTE_MINIMAL).writerow(row)
        f.write(buf.getvalue().encode('utf-8'))
    write(columns)
    for r in rows:
        if set(r)!=set(columns):raise ValueError('missing or extra column')
        # Explicit string-only export avoids silent null/type loss.
        if any(kind(r[k])!='string' for k in columns):raise ValueError('table export requires string cells; explicit coercion needed')
        if fmt=='nqsv' and any('\n' in r[k] or '\r' in r[k] for k in columns):raise ValueError('NQSV cannot contain physical newlines')
        write([r[k] for k in columns])
def scan_index(path):
    if str(path).endswith('.gz'):raise ValueError('index requires uncompressed file')
    h=hashlib.sha256();offset=0;count=0
    with open(path,'rb') as f:
        for raw in bounded_lines(f):
            payload=raw[:-1] if raw.endswith(b'\n') else raw
            if raw.endswith(b'\n') and payload.endswith(b'\r'):payload=payload[:-1]
            parse_record(payload,count+1,offset)
            h.update(raw);yield offset,len(raw),hashlib.sha256(raw).hexdigest()
            offset+=len(raw);count+=1
        yield {'version':1,'bytes':offset,'records':count,'sha256':h.hexdigest()}
def make_index(path,out):
    if pathlib.Path(path).resolve()==pathlib.Path(out).resolve():raise ValueError('index cannot overwrite source')
    with output_stream(out) as f:
        for entry in scan_index(path):f.write(json.dumps(entry,separators=(',',':')).encode()+b'\n')
def verify_index(path,index,row=None):
    found=None
    with open(index,'rb') as f:
        for i,entry in enumerate(scan_index(path)):
            b=f.readline(1024)
            if not b or json.loads(b)!=(list(entry) if isinstance(entry,tuple) else entry):raise ValueError('stale or corrupted index')
            if i==row and isinstance(entry,tuple):found=entry
        if f.read(1):raise ValueError('trailing index data')
    if row is not None:
        if found is None:raise ValueError('row out of range')
        offset,size,digest=found
        with open(path,'rb') as f:
            f.seek(offset);raw=f.read(size)
        if hashlib.sha256(raw).hexdigest()!=digest:raise ValueError('source changed during read')
        sys.stdout.buffer.write(raw.rstrip(b'\r\n')+b'\n')
def benchmark(path,repeats):
    if not 1<=repeats<=20:raise ValueError('repeats must be 1..20')
    if pathlib.Path(path).stat().st_size>64*1024**2:raise ValueError('benchmark input cap 64 MiB')
    with input_stream(path) as f:raw=f.read(64*1024**2+1)
    if len(raw)>64*1024**2:raise ValueError('benchmark expanded cap 64 MiB')
    rows=list(records(io.BytesIO(raw),max_total=64*1024**2))
    jl=b''.join(json_text(r).encode()+b'\n' for r in rows)
    nq=b''.join(encode_record(r).encode()+b'\n' for r in rows)
    out={'records':len(rows),'python':platform.python_version(),'machine':platform.machine(),'platform':platform.platform(),'repeats':repeats}
    for name,data,fn in [('nqonl',nq,lambda:sum(1 for _ in records(io.BytesIO(nq)))),('jsonl',jl,lambda:sum(1 for l in io.BytesIO(jl) if json.loads(l,parse_int=Number,parse_float=Number) is not None))]:
        fn();times=[]
        for _ in range(repeats):
            t=time.perf_counter();count=fn();times.append(time.perf_counter()-t)
            if count!=len(rows):raise ValueError('benchmark record mismatch')
        m=statistics.median(times)
        out[name]={'bytes':len(data),'gzip_bytes':len(gzip.compress(data,mtime=0)),'median_seconds':m,'records_per_second':len(rows)/m if m else None}
    print(json.dumps(out,indent=2))
def main():
    p=argparse.ArgumentParser(prog='nqonl');sub=p.add_subparsers(dest='cmd',required=True)
    v=sub.add_parser('validate');v.add_argument('input');v.add_argument('--schema')
    c=sub.add_parser('convert');c.add_argument('input');c.add_argument('output');c.add_argument('--from',dest='source',choices=['nqonl','jsonl','nqsv','csv','tsv'],required=True);c.add_argument('--to',dest='target',choices=['nqonl','jsonl','nqsv','csv','tsv'],required=True);c.add_argument('--columns',nargs='+');c.add_argument('--inherit',action='store_true');c.add_argument('--infer-types',action='store_true');c.add_argument('--nqsv-profile',choices=['native','scalar'],default='native')
    for name in ['index','verify-index','get']:
        a=sub.add_parser(name);a.add_argument('input');a.add_argument('index')
        if name=='get':a.add_argument('row',type=int)
    b=sub.add_parser('benchmark');b.add_argument('input');b.add_argument('--repeats',type=int,default=5)
    a=p.parse_args()
    try:
        if a.cmd=='validate':
            schema=None
            if a.schema:
                with open(a.schema,encoding='utf-8') as f:schema=json.load(f)
            with input_stream(a.input) as f:
                offset=0
                for i,raw in enumerate(bounded_lines(f),1):
                    payload=raw[:-1] if raw.endswith(b'\n') else raw
                    if raw.endswith(b'\n') and payload.endswith(b'\r'):payload=payload[:-1]
                    if offset+len(raw)>8*1024**3:raise Diagnostic('limit',i,offset,'stream budget exceeded')
                    r=parse_record(payload,i,offset)
                    if schema is not None:
                        try:validate_schema(r,schema)
                        except ValueError as e:raise Diagnostic('schema',i,offset,str(e)) from e
                    offset+=len(raw)
        elif a.cmd=='convert':
            with input_stream(a.input) as f,output_stream(a.output) as o:write_rows(o,read_rows(f,a.source,a.inherit,a.infer_types,a.nqsv_profile),a.target,a.columns,a.nqsv_profile)
        elif a.cmd=='index':make_index(a.input,a.index)
        elif a.cmd in ('verify-index','get'):verify_index(a.input,a.index,getattr(a,'row',None))
        elif a.cmd=='benchmark':benchmark(a.input,a.repeats)
        return 0
    except (ValueError,OSError,UnicodeError,csv.Error,OverflowError,RecursionError) as e:
        print(json.dumps(e.as_dict() if isinstance(e,Diagnostic) else {'code':'error','message':str(e)}),file=sys.stderr);return 1
if __name__=='__main__':raise SystemExit(main())
