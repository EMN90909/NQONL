# SPDX-License-Identifier: Apache-2.0
import io,unittest,tempfile,pathlib,subprocess,sys,json,gzip
from nqonl import *
from nqonl_cli import *
class Tests(unittest.TestCase):
    def test_core(self):
        s='id=18446744073709551615 name=你好 active=true tags=[ai native] a="true" b=01 nested={x=null}'
        r=parse_record(s);self.assertEqual(encode_record(r),s)
        self.assertEqual(json_record(json_text(r)),r)
        for bad in ['','a=1 a=2','a=1 "\\u0061"=2','a="\\uD800"','a=[1,2]','{a=1}','a="x"b=2','[1]']:
            with self.assertRaises(Diagnostic):parse_record(bad)
        self.assertEqual(parse_record('{}'),{})
    def test_stream(self):
        self.assertEqual(list(records(io.BytesIO(b'a=1\r\nb=2'))),[{'a':Number('1')},{'b':Number('2')}])
        with self.assertRaises(Diagnostic) as e:list(records(io.BytesIO(b'a=1\nb=')))
        self.assertEqual(e.exception.line,2);self.assertEqual(e.exception.offset,6)
    def test_schema(self):
        s={'type':'object','required':['x'],'properties':{'x':{'type':'number'}},'additionalProperties':False}
        validate_schema(parse_record('x=1'),s)
        for r in ['x="1"','a=1','x=1 a=2']:
            with self.assertRaises(ValueError):validate_schema(parse_record(r),s)
    def test_tables(self):
        self.assertEqual(list(tabular(io.BytesIO(b'a b\none two\nthree\n'),'nqsv',True)),[{'a':'one','b':'two'},{'a':'three','b':'two'}])
        self.assertEqual(list(tabular(io.BytesIO(b'a,b\n"x,y",z\n'),'csv')),[{'a':'x,y','b':'z'}])
        self.assertEqual(list(tabular(io.BytesIO(b'a\tb\nx\ty\n'),'tsv')),[{'a':'x','b':'y'}])
        with self.assertRaises(ValueError):write_rows(io.BytesIO(),[{'x':Number('1')}],'csv',['x'])
    def test_scalar_nqsv(self):
        data=b'a b c\n1 "true" false\n2 "hello world"\n'
        rows=list(tabular(io.BytesIO(data),'nqsv',True,nqsv_profile='scalar'))
        self.assertEqual(kind(rows[0]['a']),'number')
        self.assertEqual(kind(rows[0]['b']),'string')
        self.assertIs(rows[1]['c'],False)
        out=io.BytesIO()
        write_rows(out,rows,'nqsv',['a','b','c'],'scalar')
        self.assertEqual(list(tabular(io.BytesIO(out.getvalue()),'nqsv',nqsv_profile='scalar')),rows)
    def test_index_gzip(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d)/'a.nqonl';idx=pathlib.Path(d)/'a.idx';z=pathlib.Path(d)/'a.nqonl.gz'
            p.write_bytes(b'a=1\r\nb=2\n')
            make_index(p,idx);verify_index(p,idx)
            with output_stream(z) as f:f.write(p.read_bytes())
            with input_stream(z) as f:self.assertEqual(list(records(f)),[{'a':Number('1')},{'b':Number('2')}])
            p.write_bytes(b'a=2\r\nb=2\n')
            with self.assertRaises(ValueError):verify_index(p,idx)
if __name__=='__main__':unittest.main()
