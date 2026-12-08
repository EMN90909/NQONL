// SPDX-License-Identifier: Apache-2.0
#include "nqonl.h"
#ifdef NQONL_TOOLS
#include "tools.hpp"
#endif
#ifdef NQONL_NQSV
#include "nqsv.hpp"
#endif
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#ifdef NQONL_ZSTD
#include <zstd.h>
#endif
namespace {
constexpr size_t linecap=1048576,batchcap=8*1024*1024;
bool suffix(const std::string&s,const std::string& t){return s.size()>=t.size()&&s.compare(s.size()-t.size(),t.size(),t)==0;}
const uint8_t* bytes(const std::string&s){return reinterpret_cast<const uint8_t*>(s.data());}
struct Input{
 std::ifstream file;std::istream* in;bool compressed;
 std::array<char,65536> buf{},raw{};size_t pos=0,end=0;bool eof=false;
#ifdef NQONL_ZSTD
 std::unique_ptr<ZSTD_DStream,decltype(&ZSTD_freeDStream)> z{nullptr,ZSTD_freeDStream};
 ZSTD_inBuffer zin{nullptr,0,0};size_t remaining=0;
#endif
 explicit Input(const std::string& path):in(&std::cin),compressed(suffix(path,".zst")){
  if(path!="-"){file.open(path,std::ios::binary);if(!file)throw std::runtime_error("cannot open input");in=&file;}
  if(compressed){
#ifdef NQONL_ZSTD
   z.reset(ZSTD_createDStream());if(!z||ZSTD_isError(ZSTD_initDStream(z.get()))||ZSTD_isError(ZSTD_DCtx_setParameter(z.get(),ZSTD_d_windowLogMax,23)))throw std::runtime_error("zstd init failed");
#else
   throw std::runtime_error("zstd not compiled");
#endif
  }
 }
 bool refill(){
  pos=end=0;
  if(!compressed){in->read(buf.data(),buf.size());end=size_t(in->gcount());if(in->bad())throw std::runtime_error("input read failed");return end>0;}
#ifdef NQONL_ZSTD
  while(!end){
   if(zin.pos==zin.size&&!eof){in->read(raw.data(),raw.size());if(in->bad())throw std::runtime_error("input read failed");zin={raw.data(),size_t(in->gcount()),0};if(!zin.size)eof=true;}
   if(eof&&zin.pos==zin.size){if(remaining)throw std::runtime_error("truncated zstd frame");return false;}
   ZSTD_outBuffer zout{buf.data(),buf.size(),0};remaining=ZSTD_decompressStream(z.get(),&zout,&zin);
   if(ZSTD_isError(remaining))throw std::runtime_error(ZSTD_getErrorName(remaining));end=zout.pos;
  }
#endif
  return end>0;
 }
 bool line(std::string& out){
  out.clear();
  while(true){
   if(pos==end&&!refill())return !out.empty();
   const char* start=buf.data()+pos;
   const char* lf=static_cast<const char*>(std::memchr(start,'\n',end-pos));
   size_t n=lf?size_t(lf-start):end-pos;
   if(out.size()+n>linecap+1)throw std::runtime_error("record byte limit");
   out.append(start,n);pos+=n;
   if(lf){++pos;if(!out.empty()&&out.back()=='\r')out.pop_back();return true;}
  }
 }
};
struct Output{
 std::ostream& out;bool compressed;
#ifdef NQONL_ZSTD
 std::unique_ptr<ZSTD_CStream,decltype(&ZSTD_freeCStream)> z{nullptr,ZSTD_freeCStream};
 std::array<char,65536> buf{};
#endif
 explicit Output(std::ostream& o,bool c):out(o),compressed(c){
 if(c){
#ifdef NQONL_ZSTD
 z.reset(ZSTD_createCStream());if(!z||ZSTD_isError(ZSTD_initCStream(z.get(),3)))throw std::runtime_error("zstd init failed");
#else
 throw std::runtime_error("zstd not compiled");
#endif
 }}
 void write(const char* p,size_t n){
  if(!compressed){out.write(p,n);if(!out)throw std::runtime_error("write failed");return;}
#ifdef NQONL_ZSTD
  ZSTD_inBuffer in{p,n,0};while(in.pos<in.size){ZSTD_outBuffer o{buf.data(),buf.size(),0};auto s=ZSTD_compressStream2(z.get(),&o,&in,ZSTD_e_continue);if(ZSTD_isError(s))throw std::runtime_error(ZSTD_getErrorName(s));out.write(buf.data(),o.pos);}
  if(!out)throw std::runtime_error("write failed");
#endif
 }
 void finish(){
#ifdef NQONL_ZSTD
  if(compressed){ZSTD_inBuffer in{nullptr,0,0};size_t s;do{ZSTD_outBuffer o{buf.data(),buf.size(),0};s=ZSTD_compressStream2(z.get(),&o,&in,ZSTD_e_end);if(ZSTD_isError(s))throw std::runtime_error(ZSTD_getErrorName(s));out.write(buf.data(),o.pos);}while(s);}
#endif
  out.flush();if(!out)throw std::runtime_error("write failed");
 }
};
struct Record{std::string in,out;int status=0;nqonl_error error{};};
enum class Mode{validate,decode,encode};
void process(Record&r,Mode m){
 if(m==Mode::validate){r.status=nqonl_validate(bytes(r.in),r.in.size(),&r.error);return;}
 auto fn=m==Mode::decode?nqonl_decode_json:nqonl_encode_json;
 r.out.resize(r.in.size()*3+16);size_t n=0;
 r.status=fn(bytes(r.in),r.in.size(),reinterpret_cast<uint8_t*>(r.out.data()),r.out.size(),&n,&r.error);
 if(r.status==-2){r.out.resize(n);r.status=fn(bytes(r.in),r.in.size(),reinterpret_cast<uint8_t*>(r.out.data()),r.out.size(),&n,&r.error);}
 if(!r.status)r.out.resize(n);
}
}
int main(int argc,char**argv){
 try{
  if(argc<3){std::cerr<<"nqonl-native validate|to-jsonl|from-jsonl|nqsv-to-jsonl|nqsvb-to-jsonl|nqsv-from-nqonl|nqsvb-from-nqonl FILE [--workers N] [--zstd]\n";return 2;}
  std::string cmd=argv[1],path=argv[2];Mode mode;
#ifdef NQONL_TOOLS
  if(cmd=="index"||cmd=="verify-index"||cmd=="get"){
   if((cmd=="index"&&argc!=3)||(cmd=="verify-index"&&argc!=4)||(cmd=="get"&&argc!=5))throw std::runtime_error("index FILE | verify-index FILE INDEX | get FILE INDEX ROW");
   long long wanted=-1;if(cmd=="get"){size_t end=0;std::string s=argv[4];wanted=std::stoll(s,&end);if(wanted<0||end!=s.size())throw std::runtime_error("invalid row");}
   index_tool(cmd,path,cmd=="index"?"":argv[3],wanted);return 0;
  }
#endif
  if(cmd=="nqonle-encode"||cmd=="nqonlb-encode"||cmd=="nqonle-decode"||cmd=="nqonlb-decode"||cmd=="nqonle-inspect"){
   std::ifstream ifs(path,std::ios::binary);if(!ifs)throw std::runtime_error("cannot open input");
   std::string raw((std::istreambuf_iterator<char>(ifs)),std::istreambuf_iterator<char>());
   if(cmd=="nqonle-inspect"){
    nqonle_stats_t st{};if(nqonle_inspect(bytes(raw),raw.size(),&st)!=0)throw std::runtime_error("invalid NQONLE/NQONLB container");
    std::cout<<"mode="<<(st.format_mode==2?"NQONLE01":"NQONLB01")<<" profile="<<st.profile<<" records="<<st.record_count
             <<" blocks="<<st.block_count<<" total_bytes="<<st.total_bytes<<" schema_keys="<<st.schema_keys
             <<" shapes="<<st.shape_templates<<" vals="<<st.value_dict_entries<<"\n";
    return 0;
   }
   if(cmd=="nqonle-encode"||cmd=="nqonlb-encode"){
    nqonlb_profile_t prof=NQONLB_PROF_GENERAL;size_t brops=4096;
    for(int i=3;i<argc;++i){
     std::string a=argv[i];
     if(a=="--profile"&&i+1<argc){std::string p=argv[++i];if(p=="chat")prof=NQONLB_PROF_CHAT;else if(p=="code")prof=NQONLB_PROF_CODE;else if(p=="math")prof=NQONLB_PROF_MATH;else if(p=="text")prof=NQONLB_PROF_TEXT;else if(p=="train")prof=NQONLB_PROF_TRAIN;else if(p!="general")throw std::runtime_error("unknown profile");}
     else if(a=="--block-rows"&&i+1<argc)brops=std::stoul(argv[++i]);
     else throw std::runtime_error("unknown option");
    }
    uint8_t* out=nullptr;size_t olen=0;nqonle_stats_t st{};
    if(nqonle_encode_lines(bytes(raw),raw.size(),prof,cmd=="nqonle-encode"?NQONL_BIN_NQONLE:NQONL_BIN_NQONLB,brops,&out,&olen,&st)!=0)throw std::runtime_error("NQONLE encode failed");
    std::cout.write(reinterpret_cast<const char*>(out),std::streamsize(olen));
    nqonle_free(out);return 0;
   }
   int as_json=0;size_t start=0,count=0;
   for(int i=3;i<argc;++i){
    std::string a=argv[i];
    if(a=="--jsonl")as_json=1;
    else if(a=="--start"&&i+1<argc)start=std::stoul(argv[++i]);
    else if(a=="--count"&&i+1<argc)count=std::stoul(argv[++i]);
    else throw std::runtime_error("unknown option");
   }
   uint8_t* txt=nullptr;size_t tlen=0;
   if(nqonle_decode_range(bytes(raw),raw.size(),start,count,as_json,&txt,&tlen)!=0)throw std::runtime_error("NQONLE decode failed");
   std::cout.write(reinterpret_cast<const char*>(txt),std::streamsize(tlen));
   nqonle_free(txt);return 0;
  }
  bool csv=cmd=="csv-from"||cmd=="tsv-from"||cmd=="csv-to"||cmd=="tsv-to";
  bool write_nqsv=cmd=="nqsv-from-nqonl"||cmd=="nqsvb-from-nqonl";
  bool is_nqsv=cmd=="nqsv-to-jsonl"||cmd=="nqsvb-to-jsonl"||write_nqsv;
  if(cmd=="validate")mode=Mode::validate;else if(cmd=="to-jsonl"||is_nqsv||csv)mode=Mode::decode;else if(cmd=="from-jsonl")mode=Mode::encode;else throw std::runtime_error("unknown command");
  unsigned workers=1;bool zstd=false;std::string schema_path;
  for(int i=3;i<argc;++i){std::string arg=argv[i];if(arg=="--workers"&&i+1<argc){std::string n=argv[++i];size_t at=0;unsigned long k=std::stoul(n,&at);if(at!=n.size()||k<1||k>32)throw std::runtime_error("workers must be 1..32");workers=unsigned(k);}else if(arg=="--zstd")zstd=true;else if(arg=="--schema"&&i+1<argc)schema_path=argv[++i];else throw std::runtime_error("unknown option");}
  if(mode==Mode::validate&&zstd)throw std::runtime_error("validate does not write");
  if(csv||(!schema_path.empty()&&cmd=="validate")){
#ifdef NQONL_TOOLS
   if(workers!=1)throw std::runtime_error("schema/CSV tools currently sequential");
   if(cmd=="validate"){Input input(path);validate_schema_stream([&](std::string&s){return input.line(s);},schema_path);return 0;}
   Output output(std::cout,zstd);auto emit=[&](std::string_view s){output.write(s.data(),s.size());};char sep=cmd[0]=='c'?',':'\t';
   if(cmd=="csv-from"||cmd=="tsv-from")csv_import(path,sep,emit);
   else{if(schema_path.empty())throw std::runtime_error("CSV export requires --schema JSON array of column names");Input input(path);csv_export([&](std::string&s){return input.line(s);},sep,schema_path,emit);}
   output.finish();return 0;
#else
   throw std::runtime_error("schema/CSV tools require simdjson and OpenSSL build");
#endif
  }
  if(!schema_path.empty()&&!write_nqsv)throw std::runtime_error("--schema unsupported for this command");
  if(is_nqsv){
#ifdef NQONL_NQSV
   if(workers!=1)throw std::runtime_error("NQSV stateful decoding currently sequential");
   Output output(std::cout,zstd);
   auto emit=[&](std::string_view s){output.write(s.data(),s.size());output.write("\n",1);};
   if(write_nqsv){if(schema_path.empty())throw std::runtime_error("NQSV export requires --schema");Input input(path);nqsv_encode([&](std::string&s){return input.line(s);},[&](std::string_view s){output.write(s.data(),s.size());},schema_path,cmd=="nqsvb-from-nqonl");}
   else if(cmd=="nqsvb-to-jsonl")nqsv_packed_decode(path,emit);
   else{Input input(path);nqsv_text_decode([&](std::string& s){return input.line(s);},emit);}
   output.finish();return 0;
#else
   throw std::runtime_error("extended NQSV requires simdjson build");
#endif
  }
  Input input(path);Output output(std::cout,zstd);
  size_t total=0;uint64_t decoded=0;
  while(true){
   std::vector<Record> rows;rows.reserve(4096);size_t size=0;
   while(rows.size()<4096&&size<batchcap){
    Record r;if(!input.line(r.in))break;
    size+=r.in.size()+1;decoded+=r.in.size()+1;if(decoded>8ULL*1024*1024*1024)throw std::runtime_error("decoded byte budget");
    rows.push_back(std::move(r));
   }
   if(rows.empty())break;
   if(workers==1){for(auto&r:rows)process(r,mode);}
   else{
    std::atomic<size_t> next{0};std::vector<std::thread> pool;
    auto work=[&](){for(;;){size_t i=next.fetch_add(1,std::memory_order_relaxed);if(i>=rows.size())return;try{process(rows[i],mode);}catch(...){rows[i].status=-3;rows[i].error={-3,0};}}};
    try{for(unsigned i=0;i<std::min<size_t>(workers,rows.size());++i)pool.emplace_back(work);}catch(...){for(auto&t:pool)t.join();throw;}
    for(auto&t:pool)t.join();
   }
   for(auto&r:rows){++total;if(r.status){std::cerr<<"{\"code\":"<<r.status<<",\"line\":"<<total<<",\"byte_in_record\":"<<r.error.byte<<"}\n";return 1;}
    if(mode!=Mode::validate){output.write(r.out.data(),r.out.size());output.write("\n",1);}
   }
  }
  output.finish();return 0;
 }catch(const std::exception&e){std::cerr<<"nqonl-native: "<<e.what()<<"\n";return 1;}
}
