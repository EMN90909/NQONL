// SPDX-License-Identifier: Apache-2.0
#include "tools.hpp"
#include "nqonl.h"
#include <simdjson.h>
#include <openssl/evp.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <unordered_set>
#include <vector>
namespace {
constexpr size_t cap=1048576;
using S=std::string_view;
void req(bool ok,const char*s){if(!ok)throw std::runtime_error(s);}
std::string read_small(const std::string&path){
 std::ifstream f(path,std::ios::binary);req(bool(f),"cannot open configuration");std::string s(cap+1,'\0');f.read(s.data(),s.size());s.resize(size_t(f.gcount()));req(!f.bad()&&s.size()<=cap,"configuration byte limit");return s;
}
std::string convert(const std::string&s,bool decode){
 std::string out(s.size()*3+16,'\0');size_t n=0;nqonl_error e{};auto fn=decode?nqonl_decode_json:nqonl_encode_json;
 int status=fn((const uint8_t*)s.data(),s.size(),(uint8_t*)out.data(),out.size(),&n,&e);
 if(status)throw std::runtime_error("record parse error "+std::to_string(status)+" at byte "+std::to_string(e.byte));
 out.resize(n);return out;
}
std::string quote(S s){std::string o="\"";constexpr char h[]="0123456789abcdef";for(unsigned char c:s){if(c=='"'||c=='\\'){o+='\\';o+=char(c);}else if(c<32){o+="\\u00";o+=h[c>>4];o+=h[c&15];}else o+=char(c);}o+='"';return o;}
using E=simdjson::dom::element;
using O=simdjson::dom::object;
using A=simdjson::dom::array;
bool get(O o,S name,E&v){auto r=o[name];if(r.error()==simdjson::NO_SUCH_FIELD)return false;req(!r.get(v),"invalid object field");return true;}
S string(E e){S s;req(!e.get_string().get(s),"expected string");return s;}
void schema_check(E def,unsigned depth){
 req(depth<=32,"schema depth");O o;req(!def.get_object().get(o),"schema must be object");std::unordered_set<std::string> keys;
 for(auto field:o){
  req(keys.emplace(field.key).second,"duplicate schema keyword");
  if(field.key=="type"){auto t=string(field.value);req(t=="object"||t=="array"||t=="string"||t=="number"||t=="integer"||t=="boolean"||t=="null","unsupported schema type");}
  else if(field.key=="required"){A a;req(!field.value.get_array().get(a),"required must be array");std::unordered_set<std::string> seen;for(auto e:a)req(seen.emplace(string(e)).second,"duplicate required field");}
  else if(field.key=="properties"){O p;req(!field.value.get_object().get(p),"properties must be object");std::unordered_set<std::string> seen;for(auto f:p){req(seen.emplace(f.key).second,"duplicate property");schema_check(f.value,depth+1);}}
  else if(field.key=="additionalProperties"){bool b;req(!field.value.get_bool().get(b),"additionalProperties must be boolean");}
  else if(field.key=="items")schema_check(field.value,depth+1);
  else throw std::runtime_error("unsupported schema keyword: "+std::string(field.key));
 }
}
void conforms(E v,E def,unsigned depth){
 req(depth<=32,"record depth");O o;req(!def.get_object().get(o),"invalid schema");
 E t;if(get(o,"type",t)){
  auto s=string(t);bool ok=false;
  if(s=="object")ok=v.is_object();else if(s=="array")ok=v.is_array();else if(s=="string")ok=v.is_string();else if(s=="boolean")ok=v.is_bool();else if(s=="null")ok=v.is_null();else if(s=="number")ok=v.is_number();else if(s=="integer")ok=v.is_int64()||v.is_uint64();
  req(ok,"schema type mismatch");
 }
 if(v.is_object()){
  O obj=v.get_object().value();E required;
  if(get(o,"required",required)){A list;req(!required.get_array().get(list),"required must be array");for(auto k:list){E ignored;req(get(obj,string(k),ignored),"required field missing");}}
  E properties;O props;bool has=get(o,"properties",properties);if(has)props=properties.get_object().value();
  bool additional=true;E a;if(get(o,"additionalProperties",a))additional=a.get_bool().value();
  for(auto f:obj){E child;if(has&&get(props,f.key,child))conforms(f.value,child,depth+1);else req(additional,"additional property");}
 }
 if(v.is_array()){E items;if(get(o,"items",items)){A list;req(!v.get_array().get(list),"expected array");for(auto x:list)conforms(x,items,depth+1);}}
}
bool csv_record(std::istream&f,char sep,std::vector<std::string>&row){
 row.clear();std::string field;bool quoted=false,after=false,started=false,any=false;size_t bytes=0;
 while(true){
  int k=f.get();if(k==EOF){req(!f.bad()&&!quoted,"truncated quoted CSV field");if(!any)return false;row.push_back(std::move(field));return true;}
  any=true;req(++bytes<=cap,"CSV row byte limit");char c=char(k);
  if(quoted){if(c=='"'){if(f.peek()=='"'){f.get();++bytes;field+='"';}else{quoted=false;after=true;}}else field+=c;continue;}
  if(after&&c!=sep&&c!='\n'&&c!='\r')throw std::runtime_error("trailing CSV characters");
  if(c==sep){row.push_back(std::move(field));field.clear();started=after=false;req(row.size()<1024,"CSV field limit");}
  else if(c=='\n'||c=='\r'){if(c=='\r'){req(f.peek()=='\n',"bare CR in CSV");f.get();}row.push_back(std::move(field));return true;}
  else if(c=='"'){req(!started&&field.empty(),"unexpected CSV quote");quoted=true;started=true;}
  else{field+=c;started=true;}
 }
}
std::string csv_quote(S s,char sep){
 if(s.find(sep)==S::npos&&s.find('"')==S::npos&&s.find('\n')==S::npos&&s.find('\r')==S::npos)return std::string(s);
 std::string o="\"";for(char c:s){if(c=='"')o+='"';o+=c;}o+='"';return o;
}
std::string csv_line(const std::vector<std::string>&r,char sep){std::string out;for(size_t i=0;i<r.size();++i){if(i)out+=sep;out+=csv_quote(r[i],sep);}out+='\n';return out;}
struct Hash{
 std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> p{EVP_MD_CTX_new(),EVP_MD_CTX_free};
 Hash(){req(bool(p)&&EVP_DigestInit_ex(p.get(),EVP_sha256(),nullptr)==1,"SHA-256 init");}
 void add(S s){req(EVP_DigestUpdate(p.get(),s.data(),s.size())==1,"SHA-256 update");}
 std::string end(){unsigned char b[32];unsigned n=0;req(EVP_DigestFinal_ex(p.get(),b,&n)==1&&n==32,"SHA-256 final");std::string out;constexpr char h[]="0123456789abcdef";for(unsigned char c:b){out+=h[c>>4];out+=h[c&15];}return out;}
};
std::string digest(S s){Hash h;h.add(s);return h.end();}
bool rawline(std::istream&f,std::string&raw){
 raw.clear();for(;;){int c=f.get();if(c==EOF){req(!f.bad(),"read failed");return !raw.empty();}raw+=char(c);req(raw.size()<=cap+2,"record limit");if(c=='\n')return true;}
}
S payload(S r){if(!r.empty()&&r.back()=='\n'){r.remove_suffix(1);if(!r.empty()&&r.back()=='\r')r.remove_suffix(1);}return r;}
}
void validate_schema_stream(const ToolLine&line,const std::string&path){
 auto text=read_small(path);simdjson::dom::parser sp;simdjson::padded_string ps(text);E schema;req(!sp.parse(ps).get(schema),"invalid schema JSON");schema_check(schema,0);
 std::string s;uint64_t rows=0,bytes=0;simdjson::dom::parser parser;
 while(line(s)){
  ++rows;bytes+=s.size()+1;req(bytes<=8ULL*1024*1024*1024,"input byte budget");
  try{auto j=convert(s,true);simdjson::padded_string p(j);E e;req(!parser.parse(p).get(e),"record outside schema engine numeric range");conforms(e,schema,0);}
  catch(const std::exception&e){throw std::runtime_error("schema line "+std::to_string(rows)+": "+e.what());}
 }
}
void csv_import(const std::string&path,char sep,const ToolEmit&emit){
 std::ifstream f(path,std::ios::binary);req(bool(f),"cannot open CSV");std::vector<std::string> header,row;req(csv_record(f,sep,header),"CSV header required");std::unordered_set<std::string> seen;
 for(auto&k:header)req(!k.empty()&&seen.insert(k).second,"duplicate/empty CSV header");
 while(csv_record(f,sep,row)){
  req(row.size()==header.size(),"CSV width mismatch");std::string j="{";
  for(size_t i=0;i<row.size();++i){if(i)j+=',';j+=quote(header[i]);j+=':';j+=quote(row[i]);}j+='}';auto s=convert(j,false);s+='\n';emit(s);
 }
}
void csv_export(const ToolLine&line,char sep,const std::string&columns,const ToolEmit&emit){
 auto text=read_small(columns);simdjson::dom::parser sp;simdjson::padded_string ps(text);A a;req(!sp.parse(ps).get_array().get(a),"columns file must contain JSON array");std::vector<std::string> h;std::unordered_set<std::string> seen;
 for(auto x:a){auto s=string(x);req(!s.empty()&&seen.emplace(s).second&&h.size()<1024,"invalid CSV column");h.emplace_back(s);}req(!h.empty(),"columns required");emit(csv_line(h,sep));
 std::string s;simdjson::dom::parser parser;
 while(line(s)){
  auto j=convert(s,true);simdjson::padded_string p(j);O o;req(!parser.parse(p).get_object().get(o)&&o.size()==h.size(),"CSV column mismatch");std::vector<std::string> row;
  for(auto&k:h){E v;req(get(o,k,v)&&v.is_string(),"CSV export requires string cells");row.emplace_back(string(v));}
  emit(csv_line(row,sep));
 }
}
void index_tool(const std::string&cmd,const std::string&source,const std::string&ix,long long wanted){
 req(source!=ix,"source and index must differ");req(source.size()<4||source.substr(source.size()-4)!=".zst","index requires uncompressed NQONL");
 std::ifstream f(source,std::ios::binary),index;req(bool(f),"cannot open source");
 if(cmd!="index"){index.open(ix,std::ios::binary);req(bool(index),"cannot open index");}
 std::string raw,entry,selected;Hash all;uint64_t offset=0,rows=0;bool found=false;
 auto check=[&](const std::string&s){
  if(cmd=="index"){std::cout<<s<<'\n';req(bool(std::cout),"index write failure");}
  else{req(rawline(index,entry),"truncated index");if(!entry.empty()&&entry.back()=='\n')entry.pop_back();req(entry==s,"stale or corrupt index");}
 };
 while(rawline(f,raw)){
  auto p=payload(raw);nqonl_error e{};req(!nqonl_validate((const uint8_t*)p.data(),p.size(),&e),"invalid source record");
  all.add(raw);check("["+std::to_string(offset)+","+std::to_string(raw.size())+",\""+digest(raw)+"\"]");
  if(wanted>=0&&uint64_t(wanted)==rows){selected=std::string(p);found=true;}
  offset+=raw.size();++rows;req(offset<=8ULL*1024*1024*1024,"index input budget");
 }
 check("{\"version\":1,\"bytes\":"+std::to_string(offset)+",\"records\":"+std::to_string(rows)+",\"sha256\":\""+all.end()+"\"}");
 if(cmd!="index")req(!rawline(index,entry),"trailing index data");
 if(cmd=="get"){req(found,"row not found");std::cout<<selected<<'\n';}
}
