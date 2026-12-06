// SPDX-License-Identifier: Apache-2.0
#include "nqonl.h"
#include <cassert>
#include <cstring>
#include <string>
#include <iostream>
static const uint8_t* b(const char*s){return reinterpret_cast<const uint8_t*>(s);}
int main(){
 assert(nqonl_abi_version()==1);
 const char* s="id=18446744073709551615 name=你好 tags=[ai native] a=\"true\" n={x=null}";
 const char* j="{\"id\":18446744073709551615,\"name\":\"你好\",\"tags\":[\"ai\",\"native\"],\"a\":\"true\",\"n\":{\"x\":null}}";
 uint8_t out[1024];size_t n=0;nqonl_error e{};
 assert(nqonl_validate(b(s),strlen(s),&e)==0);
 assert(nqonl_decode_json(b(s),strlen(s),out,sizeof out,&n,&e)==0);
 assert(std::string((char*)out,n)==j);
 assert(nqonl_encode_json(b(j),strlen(j),out,sizeof out,&n,&e)==0);
 assert(std::string((char*)out,n)==s);
 for(const char* bad:{"","a=1 a=2","a=1 \"\\u0061\"=2","a=\"\\uD800\"","a=[1,2]","{a=1}","a=\"x\"b=2","[1]","a=x\n","a=\xc0\x80"})assert(nqonl_validate(b(bad),strlen(bad),&e)<0);
 assert(nqonl_decode_json(b(s),strlen(s),nullptr,0,&n,&e)==-2&&n==strlen(j));
 std::cout<<"native ABI roundtrip passed\n";
}
