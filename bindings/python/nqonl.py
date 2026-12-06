# SPDX-License-Identifier: Apache-2.0
"""Strict NQONL 0.1 portable Python binding. Native Noqeri core is separate."""
import json, re, unicodedata, decimal
MAX_LINE=1048576
MAX_DEPTH=32
MAX_KEYS=1024
NUMBER=re.compile(r'-?(?:0|[1-9][0-9]*)(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?\Z')
KEY=re.compile(r'[A-Za-z_][A-Za-z0-9_.-]*\Z')
RESERVED={'true':True,'false':False,'null':None}
class Number(str):
    """Exact JSON numeric spelling, never an implicitly rounded float."""
class Diagnostic(ValueError):
    def __init__(self,code,line,offset,message):
        self.code,self.line,self.offset,self.message=code,line,offset,message
        super().__init__(f'{code}: line {line}, byte {offset}: {message}')
    def as_dict(self):
        return dict(code=self.code,line=self.line,byte_offset=self.offset,message=self.message)
def scalar_string(s):
    s.encode('utf-8','strict')
    return s
def bare(c):
    return not(c.isspace() or unicodedata.category(c)=='Cc' or c in '={}[],\"\\')
def classify(s):
    if s in RESERVED:return RESERVED[s]
    if NUMBER.fullmatch(s):
        if len(s)>4096:raise ValueError('numeric lexeme exceeds limit')
        return Number(s)
    return s
class Parser:
    def __init__(self,s,line,base):
        self.s,self.i,self.line,self.base,self.keys=s,0,line,base,0
    def fail(self,msg,code='syntax'):
        raise Diagnostic(code,self.line,self.base+len(self.s[:self.i].encode('utf-8')),msg)
    def ws(self):
        start=self.i
        while self.i<len(self.s) and self.s[self.i] in ' \t':self.i+=1
        return self.i>start
    def peek(self):return self.s[self.i:self.i+1]
    def quoted(self):
        try:
            v,end=json.JSONDecoder().raw_decode(self.s,self.i)
            if not isinstance(v,str):self.fail('expected string')
            scalar_string(v)
        except (ValueError,UnicodeError):self.fail('invalid quoted string')
        self.i=end
        return v
    def key(self):
        if self.peek()=='"':return self.quoted()
        m=re.match(r'[A-Za-z_][A-Za-z0-9_.-]*',self.s[self.i:])
        if not m:self.fail('expected key')
        self.i+=len(m[0]);return m[0]
    def value(self,depth):
        if depth>MAX_DEPTH:self.fail('nesting limit','limit')
        c=self.peek()
        if c=='"':return self.quoted()
        if c=='{':return self.object(depth,True)
        if c=='[':
            self.i+=1;self.ws();a=[]
            if self.peek()==']':self.i+=1;return a
            while True:
                a.append(self.value(depth+1));sep=self.ws()
                if self.peek()==']':self.i+=1;return a
                if not sep or not self.peek():self.fail('expected array separator or ]')
        start=self.i
        while self.i<len(self.s) and bare(self.s[self.i]):self.i+=1
        if start==self.i:self.fail('expected value')
        try:return classify(self.s[start:self.i])
        except ValueError:self.fail('numeric lexeme exceeds limit','limit')
    def object(self,depth,braced):
        if braced:self.i+=1
        self.ws();d={}
        if braced and self.peek()=='}':self.i+=1;return d
        while True:
            k=self.key()
            if k in d:self.fail('duplicate key','duplicate')
            self.keys+=1
            if self.keys>MAX_KEYS:self.fail('field limit','limit')
            self.ws()
            if self.peek()!='=':self.fail('expected =')
            self.i+=1;self.ws();d[k]=self.value(depth+1)
            sep=self.ws()
            if braced and self.peek()=='}':self.i+=1;break
            if not braced and not self.peek():break
            if not sep or not self.peek():self.fail('expected field separator')
        self.keys-=len(d)
        return d
def parse_record(data,line=1,offset=0):
    if isinstance(data,str):
        try:data=data.encode('utf-8')
        except UnicodeError as e:raise Diagnostic('utf8',line,offset,'invalid Unicode') from e
    if len(data)>MAX_LINE:raise Diagnostic('limit',line,offset,'record too large')
    try:s=data.decode('utf-8')
    except UnicodeDecodeError as e:raise Diagnostic('utf8',line,offset+e.start,'invalid UTF-8') from e
    if s.startswith('\ufeff') or '\r' in s or '\n' in s:raise Diagnostic('syntax',line,offset,'BOM or raw newline')
    p=Parser(s,line,offset);p.ws()
    if p.peek()=='{':
        p.i+=1;p.ws()
        if p.peek()!='}':p.fail('only empty top-level object may use braces')
        p.i+=1;v={}
    elif not p.peek():p.fail('blank record')
    else:v=p.object(0,False)
    p.ws()
    if p.peek():p.fail('trailing input')
    return v
def q(s):return json.dumps(scalar_string(s),ensure_ascii=False,separators=(',',':'))
def number_text(v):
    if isinstance(v,Number):s=str(v)
    elif isinstance(v,(int,float,decimal.Decimal)):s=str(v)
    else:raise TypeError('not a number')
    if len(s)>4096 or not NUMBER.fullmatch(s):raise ValueError('invalid numeric value')
    return s
def emit(v,depth=0,mode='nqonl',active=0):
    if depth>MAX_DEPTH:raise ValueError('nesting limit')
    if v is None:return 'null'
    if v is True:return 'true'
    if v is False:return 'false'
    if isinstance(v,(Number,int,float,decimal.Decimal)):return number_text(v)
    if isinstance(v,str):
        scalar_string(v)
        if mode=='json' or not v or v in RESERVED or NUMBER.fullmatch(v) or not all(map(bare,v)):return q(v)
        return v
    if isinstance(v,list):
        return '['+(',' if mode=='json' else ' ').join(emit(x,depth+1,mode,active) for x in v)+']'
    if isinstance(v,dict):
        if active+len(v)>MAX_KEYS:raise ValueError('field limit')
        parts=[]
        for k,x in v.items():
            if not isinstance(k,str):raise ValueError('nonstring key')
            name=k if mode=='nqonl' and KEY.fullmatch(k) else q(k)
            parts.append(name+(':' if mode=='json' else '=')+emit(x,depth+1,mode,active+len(v)))
        s=(',' if mode=='json' else ' ').join(parts)
        return s if mode=='nqonl' and depth==0 and s else '{'+s+'}'
    raise TypeError('unsupported value')
def encode_record(v):
    if not isinstance(v,dict):raise ValueError('expected object')
    s=emit(v)
    if len(s.encode('utf-8'))>MAX_LINE:raise ValueError('record too large')
    return s
def json_text(v):return emit(v,mode='json')
def json_record(s):
    def pairs(p):
        d={}
        for k,v in p:
            if k in d:raise ValueError('duplicate JSON key')
            d[k]=v
        return d
    def bad(v):raise ValueError('nonfinite JSON number')
    v=json.loads(s,parse_int=Number,parse_float=Number,parse_constant=bad,object_pairs_hook=pairs)
    encode_record(v)
    return v
def records(stream,max_total=8*1024**3):
    line=0;offset=0
    while True:
        raw=stream.readline(MAX_LINE+3)
        if not raw:return
        line+=1
        if offset+len(raw)>max_total:raise Diagnostic('limit',line,offset,'stream budget exceeded')
        if raw.endswith(b'\n'):
            data=raw[:-1]
            if data.endswith(b'\r'):data=data[:-1]
        else:data=raw
        yield parse_record(data,line,offset)
        offset+=len(raw)
def write_records(stream,rows):
    for row in rows:stream.write(encode_record(row).encode('utf-8')+b'\n')
def kind(v):
    if v is None:return 'null'
    if isinstance(v,bool):return 'boolean'
    if isinstance(v,(Number,int,float,decimal.Decimal)):return 'number'
    if isinstance(v,str):return 'string'
    if isinstance(v,list):return 'array'
    if isinstance(v,dict):return 'object'
    raise ValueError('unsupported type')
def validate_schema(v,schema,path='$'):
    """Explicit subset: type, properties, required, additionalProperties, items."""
    if not isinstance(schema,dict) or set(schema)-{'type','properties','required','additionalProperties','items'}:raise ValueError('unsupported schema keyword')
    t=schema.get('type')
    types=t if isinstance(t,list) else [t]
    if t is not None and (not types or any(x not in ('null','boolean','number','integer','string','array','object') for x in types)):raise ValueError('invalid schema type')
    actual=kind(v)
    if t is not None and actual not in types:
        if not(actual=='number' and 'integer' in types and decimal.Decimal(number_text(v))%1==0):raise ValueError(path+': type mismatch')
    if actual=='object':
        props=schema.get('properties',{})
        req=schema.get('required',[])
        if not isinstance(props,dict) or not isinstance(req,list) or any(not isinstance(k,str) for k in req):raise ValueError('invalid schema')
        for k in req:
            if k not in v:raise ValueError(path+': missing '+k)
        for k,x in v.items():
            if k in props:validate_schema(x,props[k],path+'.'+k)
            elif schema.get('additionalProperties',True) is False:raise ValueError(path+': unexpected '+k)
    if actual=='array' and 'items' in schema:
        for i,x in enumerate(v):validate_schema(x,schema['items'],f'{path}[{i}]')
