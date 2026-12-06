// SPDX-License-Identifier: Apache-2.0
#include "nqonl.h"
#include <simdjson.h>
#include <chrono>
#include <iostream>
#include <vector>
#include <algorithm>
#include <string>
#include <cstdlib>
#include <cstdint>
using clock_type=std::chrono::steady_clock;
template<class F> double median(F fn){fn();std::vector<double> s;for(int i=0;i<5;++i){auto t=clock_type::now();fn();s.push_back(std::chrono::duration<double>(clock_type::now()-t).count());}std::sort(s.begin(),s.end());return s[2];}
int main(int argc,char**argv){
 size_t n=argc>1?std::stoull(argv[1]):1000000;if(!n||n>5000000)return 2;
 std::vector<std::string> nq;std::vector<simdjson::padded_string> jl;nq.reserve(n);jl.reserve(n);size_t nb=0,jb=0;
 for(size_t i=0;i<n;++i){
  std::string s="id="+std::to_string(i)+" text=\"Noqeri training sample\" active=true tags=[ai native] score=123.25";
  std::string j="{\"id\":"+std::to_string(i)+",\"text\":\"Noqeri training sample\",\"active\":true,\"tags\":[\"ai\",\"native\"],\"score\":123.25}";
  nb+=s.size()+1;jb+=j.size()+1;nq.push_back(std::move(s));jl.emplace_back(j);
 }
 simdjson::dom::parser p;nqonl_error e{};size_t len=0;std::vector<uint8_t> out(1024);
 // Check semantic equivalence using JSON projection before measuring.
 for(size_t i=0;i<n;++i){
  auto&s=nq[i];if(nqonl_decode_json((const uint8_t*)s.data(),s.size(),out.data(),out.size(),&len,&e)||std::string_view((const char*)out.data(),len)!=std::string_view(jl[i].data(),jl[i].size()))return 3;
 }
 double a=median([&]{for(auto&s:nq)if(nqonl_validate((const uint8_t*)s.data(),s.size(),&e))std::abort();});
 double b=median([&]{for(auto&s:jl){simdjson::dom::element v;if(p.parse(s).get(v))std::abort();}});
 double c=median([&]{for(auto&s:nq)if(nqonl_decode_json((const uint8_t*)s.data(),s.size(),out.data(),out.size(),&len,&e))std::abort();});
 std::cout<<"records="<<n<<" repeats=5 nqonl_bytes="<<nb<<" jsonl_bytes="<<jb<<"\n"
 <<"nqonl_validation_rows_per_s="<<n/a<<"\nsimdjson_dom_rows_per_s="<<n/b<<"\nnqonl_json_projection_rows_per_s="<<n/c<<"\n";
}
