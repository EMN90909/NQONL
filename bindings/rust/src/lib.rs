// SPDX-License-Identifier: Apache-2.0
//! CLI-backed streaming adapter. Delivers JSONL bytes without numeric coercion.
use std::io::{self,BufRead,BufReader};
use std::process::{Command,Stdio};
pub fn records<F>(python:&str,path:&str,mut consume:F)->io::Result<()> where F:FnMut(&[u8])->io::Result<()> {
 let mut child=Command::new(python).args(["-m","nqonl_cli","convert",path,"-","--from","nqonl","--to","jsonl"]).stdout(Stdio::piped()).spawn()?;
 let result=(||{let mut r=BufReader::new(child.stdout.take().unwrap());let mut line=Vec::new();loop{
  line.clear();let n=r.read_until(b'\n',&mut line)?;if n==0{break}if n>8*1024*1024{return Err(io::Error::new(io::ErrorKind::InvalidData,"record limit"))}consume(&line)?;
 }Ok(())})();
 if result.is_err(){let _=child.kill();let _=child.wait();return result}
 if !child.wait()?.success(){return Err(io::Error::new(io::ErrorKind::Other,"NQONL CLI failed"))}Ok(())
}

#[cfg(test)]
mod tests {
 use super::*;
 #[test] fn exact(){let mut got=Vec::new();records("python3","../../binding-fixture.nqonl",|b|{got.extend_from_slice(b);Ok(())}).unwrap();assert_eq!(got,b"{\"id\":18446744073709551615,\"text\":\"true\"}\n");}
}
