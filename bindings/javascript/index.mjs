// SPDX-License-Identifier: Apache-2.0
// CLI process binding. Does not require or embed a second grammar.
import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';
import {once} from 'node:events';
export async function* records(path,{python='python3',env=process.env}={}){
 const p=spawn(python,['-m','nqonl_cli','convert',path,'-','--from','nqonl','--to','jsonl'],{env,stdio:['ignore','pipe','inherit']});
 const done=once(p,'close'); const lines=createInterface({input:p.stdout,crlfDelay:Infinity});
 try{
  // JSON text preserves numbers. Caller selects numeric decoding policy.
  for await(const line of lines)yield line;
  const [code]=await done;if(code!==0)throw new Error('NQONL CLI failed: '+code);
 }finally{lines.close();if(p.exitCode===null)p.kill();await done.catch(()=>{});}
}
