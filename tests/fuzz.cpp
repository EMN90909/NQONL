// SPDX-License-Identifier: Apache-2.0
#include "nqonl.h"
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cstdint>
extern "C" int LLVMFuzzerTestOneInput(const uint8_t*d,size_t n){
 if(n>1048576)return 0;
 nqonl_error e{};size_t len=0;
 int v=nqonl_validate(d,n,&e);
 std::vector<uint8_t> out(n*3+32);
 int r=nqonl_decode_json(d,n,out.data(),out.size(),&len,&e);
 if(v==0&&r!=0&&r!=-2)std::abort();
 if(v!=0&&r==0)std::abort();
 if(r==0){
 // Force complete parser by providing exact output capacity (unless n=0).
 std::vector<uint8_t> slow(len);
 size_t slow_len=0;
 int slow_r=nqonl_decode_json(d,n,slow.data(),slow.size(),&slow_len,&e);
 if(slow_r!=0||slow_len!=len||!std::equal(slow.begin(),slow.end(),out.begin()))std::abort();
 std::vector<uint8_t> back(len*3+32);size_t k=0;
  int s=nqonl_encode_json(out.data(),len,back.data(),back.size(),&k,&e);
  // JSON projection can exceed the input record limit.
  if(len<=1048576&&s==0&&nqonl_validate(back.data(),k,&e)!=0)std::abort();
 }
 return 0;
}
