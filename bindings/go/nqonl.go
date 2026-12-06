// SPDX-License-Identifier: Apache-2.0
// Package nqonl provides a CLI-backed, exact-number JSONL record stream.
package nqonl
import("bufio";"context";"io";"os";"os/exec")
func Records(ctx context.Context, python,path string, consume func([]byte) error) error {
 c:=exec.CommandContext(ctx,python,"-m","nqonl_cli","convert",path,"-","--from","nqonl","--to","jsonl")
 c.Stderr=os.Stderr
 out,err:=c.StdoutPipe();if err!=nil{return err}
 if err=c.Start();err!=nil{return err}
 s:=bufio.NewScanner(out);s.Buffer(make([]byte,65536),8*1024*1024)
 for s.Scan(){if err=consume(append([]byte(nil),s.Bytes()...));err!=nil{_ = c.Process.Kill();_ = c.Wait();return err}}
 if err=s.Err();err!=nil{_ = c.Process.Kill();_ = c.Wait();return err}
 _,_=io.Copy(io.Discard,out)
 return c.Wait()
}
