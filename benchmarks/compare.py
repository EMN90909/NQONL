# SPDX-License-Identifier: Apache-2.0
"""Reproducible synthetic benchmark: equal object records, bounded read loops."""
import argparse,gzip,hashlib,io,json,platform,random,statistics,time,tracemalloc
from nqonl import *
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--records',type=int,default=10000);p.add_argument('--repeats',type=int,default=5)
    a=p.parse_args()
    if not 1<=a.records<=100000 or not 1<=a.repeats<=20:raise ValueError('benchmark limits')
    rng=random.Random(42)
    rows=[{'id':i,'text':rng.choice(['hello world','Nairobi','你好','Noqeri training sample','true']),'active':i%2==0,'labels':['train','validation'],'meta':{'score':Number(f'{rng.randrange(10000)}.25'),'name':f'item-{i%100}'},'big':Number('18446744073709551615'),'optional':None} for i in range(a.records)]
    def write(fn):
        o=io.BytesIO()
        for row in rows:o.write(fn(row).encode('utf-8')+b'\n')
        return o.getvalue()
    def read_json(data):
        def pairs(p):
            out={}
            for k,v in p:
                if k in out:raise ValueError('duplicate')
                out[k]=v
            return out
        def bad(v):raise ValueError('nonfinite')
        for line in io.BytesIO(data):yield json.loads(line,parse_int=Number,parse_float=Number,parse_constant=bad,object_pairs_hook=pairs)
    def digest(it):
        h=hashlib.sha256();n=0
        for row in it:h.update(json_text(row).encode()+b'\n');n+=1
        return n,h.hexdigest()
    def measure(fn):
        fn();samples=[]
        for _ in range(a.repeats):
            start=time.perf_counter();fn();samples.append(time.perf_counter()-start)
        tracemalloc.start()
        try:fn();peak=tracemalloc.get_traced_memory()[1]
        finally:tracemalloc.stop()
        return {'median_s':statistics.median(samples),'records_per_s':a.records/statistics.median(samples),'python_peak_alloc_bytes':peak}
    result={'seed':42,'records':a.records,'repeats':a.repeats,'python':platform.python_version(),'platform':platform.platform(),'note':'Python codecs only; JSON uses stdlib parsing with duplicate and exact numeric hooks. JSONL writer uses matching exact numeric serializer. Digest verification outside timing.'}
    expect=digest(rows)
    for name,fn,reader in [('nqonl',encode_record,lambda b:records(io.BytesIO(b))),('jsonl',json_text,read_json)]:
        data=write(fn)
        if digest(reader(data))!=expect:raise ValueError('roundtrip mismatch')
        result[name]={'bytes':len(data),'gzip_bytes':len(gzip.compress(data,mtime=0)),'parse':measure(lambda:sum(1 for _ in reader(data))),'write':measure(lambda:write(fn))}
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
