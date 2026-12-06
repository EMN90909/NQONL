// SPDX-License-Identifier: Apache-2.0
// Native reader for the upstream NQSV scalar, typed text and NQSVB001 profiles.
#include "nqsv.hpp"
#include "nqonl.h"
#include <simdjson.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>
namespace {
using S=std::string_view;
constexpr size_t cap=1048574, framecap=64*1024*1024, outputcap=256*1024*1024;
void req(bool ok,const char* msg){if(!ok)throw std::runtime_error(std::string("NQSV: ")+msg);}
bool space(char c){return c==' '||c=='\t';}
bool letter(char c){return(c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='_';}
bool digit(char c){return c>='0'&&c<='9';}
bool name(S s){return !s.empty()&&letter(s[0])&&std::all_of(s.begin()+1,s.end(),[](char c){return letter(c)||digit(c)||c=='-';});}
std::vector<std::string> tokens(S s){
 req(s.size()<=cap&&s.find('\n')==S::npos&&s.find('\r')==S::npos&&s.find("\xef\xbb\xbf")==S::npos,"physical line");
 std::vector<std::string> out;
 for(size_t i=0;i<s.size();){
  if(space(s[i])){++i;continue;}
  size_t a=i;
  if(s[i]=='"'){++i;bool closed=false;while(i<s.size()){char c=s[i++];if(c=='\\'){if(i==s.size())break;++i;}else if(c=='"'){closed=true;break;}}req(closed,"unterminated quoted cell");}
  else{while(i<s.size()&&!space(s[i])){req(s[i]!='"',"invalid token");++i;}}
  req(i==s.size()||space(s[i]),"missing cell separator");
  out.emplace_back(s.substr(a,i-a));req(out.size()<=4098,"too many tokens");
 }
 return out;
}
std::string quote(S s){
 std::string o="\"";constexpr char h[]="0123456789abcdef";
 for(unsigned char c:s){if(c=='"'||c=='\\'){o+='\\';o+=char(c);}else if(c<32){o+="\\u00";o+=h[c>>4];o+=h[c&15];}else o+=char(c);}o+='"';return o;
}
std::string decoded_string(const std::string& j){
 simdjson::dom::parser p;simdjson::padded_string in(j);std::string_view v;
 req(!p.parse(in).get_string().get(v),"expected UTF-8 string");return std::string(v);
}
std::string scalar(const std::string& t){
 std::string src="v="+t;std::string out(src.size()*3+16,'\0');size_t n=0;nqonl_error e{};
 req(!nqonl_decode_json(reinterpret_cast<const uint8_t*>(src.data()),src.size(),reinterpret_cast<uint8_t*>(out.data()),out.size(),&n,&e),"invalid scalar");
 req(n>=7,"invalid scalar projection");out.resize(n);std::string v=out.substr(5,n-6);
 req(!v.empty()&&v[0]!='{'&&v[0]!='[',"nested cell");return v;
}
bool canon_unsigned(S s){return !s.empty()&&(s.size()==1||s[0]!='0')&&std::all_of(s.begin(),s.end(),digit);}
bool canon_integer(S s){if(!s.empty()&&s[0]=='-')s.remove_prefix(1);return canon_unsigned(s);}
int64_t integer(S s){int64_t n=0;auto r=std::from_chars(s.data(),s.data()+s.size(),n);req(r.ec==std::errc()&&r.ptr==s.data()+s.size(),"integer range");return n;}
enum class Type{str,boolean,u8,u16,u32,i8,i16,i32,f32,f64};
Type type(S s){
 if(s=="str")return Type::str;if(s=="bool")return Type::boolean;
 if(s=="u8")return Type::u8;if(s=="u16")return Type::u16;if(s=="u32")return Type::u32;
 if(s=="i8")return Type::i8;if(s=="i16")return Type::i16;if(s=="i32")return Type::i32;
 if(s=="f32")return Type::f32;if(s=="f64")return Type::f64;throw std::runtime_error("NQSV: unsupported schema type");
}
bool ints(Type t){return t>=Type::u8&&t<=Type::i32;}
int width(Type t){switch(t){case Type::u8:case Type::i8:return 1;case Type::u16:case Type::i16:return 2;case Type::u32:case Type::i32:case Type::f32:return 4;case Type::f64:return 8;default:return 0;}}
bool signed_type(Type t){return t>=Type::i8&&t<=Type::i32;}
bool integer_range(int64_t n,Type t){int b=width(t)*8;if(signed_type(t))return n>=-(int64_t(1)<<(b-1))&&n<(int64_t(1)<<(b-1));return n>=0&&uint64_t(n)<(uint64_t(1)<<b);}
struct Col{std::string name,key;Type type=Type::str;bool nullable=false,inherit=false,delta=false,has_default=false,has_dict=false;std::string default_value;std::vector<std::string> dict;};
std::string finite(double d){
 req(std::isfinite(d),"nonfinite float");
 if(d==0)return "0";
 std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(std::numeric_limits<double>::max_digits10)<<d;return o.str();
}
std::string literal(const std::string&t,const Col&c){
 auto v=scalar(t);
 if(v=="null"&&c.nullable)return v;
 if(c.type==Type::str&&v.front()=='"')return quote(decoded_string(v));
 if(c.type==Type::boolean){
  if(t=="1"||t=="true")return "true";if(t=="0"||t=="false")return "false";
 }else if(ints(c.type)&&canon_integer(t)){
  auto x=integer(t);req(integer_range(x,c.type),"typed integer overflow");return std::to_string(x);
 }else if((c.type==Type::f32||c.type==Type::f64)&&v.front()!='"'&&v!="true"&&v!="false"&&v!="null"){
  std::istringstream in(v);in.imbue(std::locale::classic());double d=0;in>>d;req(bool(in)&&in.peek()==std::char_traits<char>::eof(),"invalid float");
  if(c.type==Type::f32)d=static_cast<float>(d);return finite(d);
 }
 throw std::runtime_error("NQSV: invalid typed cell for "+c.name);
}
void rowadd(std::string& row,const Col&c,S v){
 if(row.size()>1)row+=',';
 row+=c.key;row+=':';row+=v;req(row.size()<=cap*3+16,"decoded record too large");
}
struct TextReader{
 std::vector<Col> cols;std::unordered_map<std::string,size_t> by;std::vector<std::string> prev;
 bool typed=false,started=false;size_t metadata=0;
 void add(Col c){req(cols.size()<1024&&!c.name.empty()&&by.emplace(c.name,cols.size()).second,"invalid schema width or duplicate column");c.key=quote(c.name);cols.push_back(std::move(c));}
 void meta(S s){metadata+=s.size()+1;req(metadata<=8*1024*1024,"metadata budget");}
 Col& column(const std::string&s){auto p=by.find(s);req(p!=by.end(),"unknown column");return cols[p->second];}
 void consume(const std::string& line,const NqsvEmit& emit){
  auto ts=tokens(line);
  if(cols.empty()){
   req(!ts.empty(),"missing header");meta(line);typed=ts[0]=="@schema"&&line.rfind("@schema",0)==0;
   if(typed){
    for(size_t i=1;i<ts.size();++i){auto s=ts[i];size_t k=s.find(':');req(k!=S::npos&&name(S(s).substr(0,k)),"invalid schema field");Col c;c.name=s.substr(0,k);auto ty=s.substr(k+1);if(!ty.empty()&&ty.back()=='?'){c.nullable=true;ty.pop_back();}c.type=type(ty);add(std::move(c));}
   }else for(auto&t:ts){Col c;c.name=decoded_string(scalar(t));add(std::move(c));}
   req(!cols.empty(),"empty schema");return;
  }
  if(ts.empty()){req(typed,"blank legacy row");return;}
  if(typed&&ts[0][0]=='@'){
   auto op=ts[0];
   if(op=="@block"){req(ts.size()==1,"invalid block");started=true;prev.clear();return;}
   req(!started,"metadata after data");meta(line);
   if(op=="@inherit"||op=="@delta"){
    req(ts.size()>1,"empty directive");
    for(size_t i=1;i<ts.size();++i){auto&c=column(ts[i]);if(op=="@inherit"){req(!c.inherit,"duplicate inheritance");c.inherit=true;}else{req(!c.delta&&ints(c.type),"invalid delta column");c.delta=true;}}
   }else if(op=="@default"){
    req(ts.size()==3,"invalid default");auto&c=column(ts[1]);req(!c.has_default,"duplicate default");c.default_value=literal(ts[2],c);c.has_default=true;
   }else if(op=="@dict"){
    req(ts.size()>2,"empty dictionary");auto&c=column(ts[1]);req(c.type==Type::str&&!c.has_dict,"invalid dictionary");c.has_dict=true;
    std::unordered_set<std::string> seen;for(size_t i=2;i<ts.size();++i){auto v=literal(ts[i],c);req(v.front()=='"'&&seen.insert(v).second,"invalid dictionary cell");c.dict.push_back(std::move(v));}
   }else throw std::runtime_error("NQSV: unknown directive");
   return;
  }
  started=true;req(ts.size()<=cols.size()&&(typed||ts.size()==cols.size()),"row width");
  std::vector<std::string> next;next.reserve(cols.size());std::string row="{";
  for(size_t i=0;i<cols.size();++i){
   auto&c=cols[i];std::string v;
   if(!typed)v=scalar(ts[i]);
   else if(i>=ts.size()||ts[i]=="~"){
    if(c.inherit&&!prev.empty())v=prev[i];else if(c.has_default)v=c.default_value;else throw std::runtime_error("NQSV: unresolved missing cell");
   }else{
    auto&t=ts[i];S s=t;
    if(c.has_dict&&s[0]=='$'&&canon_unsigned(s.substr(1))){
     int64_t k=integer(s.substr(1));req(k>=0&&uint64_t(k)<c.dict.size(),"dictionary index");v=c.dict[size_t(k)];
    }else if(c.delta&&s.size()>2&&s[0]=='~'&&(s[1]=='+'||s[1]=='-')&&canon_unsigned(s.substr(2))){
     req(!prev.empty()&&prev[i]!="null","delta missing base");int64_t d=integer(s.substr(2)),base=integer(prev[i]);
     req(d<=9007199254740991LL,"delta range");
     v=literal(std::to_string(s[1]=='+'?base+d:base-d),c);
    }else v=literal(t,c);
   }
   rowadd(row,c,v);next.push_back(std::move(v));
  }
  row+='}';emit(row);prev=std::move(next);
 }
};
uint64_t le(const unsigned char*p,int n){uint64_t x=0;for(int i=0;i<n;++i)x|=uint64_t(p[i])<<(8*i);return x;}
void read_exact(std::istream&f,void*p,size_t n){f.read(static_cast<char*>(p),n);req(size_t(f.gcount())==n,"truncated packed file");}
std::vector<Col> schema(const std::string& json){
 simdjson::dom::parser parser;simdjson::padded_string p(json);simdjson::dom::array a;
 req(!parser.parse(p).get_array().get(a),"invalid packed schema");TextReader r;
 for(auto item:a){std::string_view n,t;req(!item["name"].get_string().get(n)&&name(n)&&!item["type"].get_string().get(t),"invalid schema field");
  Col c;c.name=std::string(n);c.type=type(t);auto nullable=item["nullable"];if(nullable.error()!=simdjson::NO_SUCH_FIELD)req(!nullable.get_bool().get(c.nullable),"invalid nullable flag");r.add(std::move(c));}
 req(!r.cols.empty(),"empty schema");return r.cols;
}
void block(const std::vector<unsigned char>&b,const std::vector<Col>&cols,const NqsvEmit&emit){
 size_t at=0;auto take=[&](size_t n){req(n<=b.size()-at,"truncated frame");auto p=b.data()+at;at+=n;return p;};
 uint64_t n=le(take(4),4);req(n>0&&n<=65536,"packed row count");
 req(n*cols.size()<=4*1024*1024,"decoded cell budget");
 std::vector<std::string> rows(size_t(n),"{");size_t total=rows.size();size_t bits=(n+7)/8;
 auto bit=[](const unsigned char*p,size_t i){return (p[i/8]>>(i%8))&1;};
 for(auto&c:cols){
  auto valid=c.nullable?take(bits):nullptr;const unsigned char*data=nullptr;
  if(c.type==Type::boolean)data=take(bits);else if(c.type!=Type::str)data=take(size_t(n)*width(c.type));
  for(size_t i=0;i<n;++i){
   bool present=!valid||bit(valid,i);std::string v;
   if(c.type==Type::str){
    size_t len=le(take(4),4);auto p=take(len);req(present||len==0,"noncanonical null string");
    if(present){req(len<=cap,"packed string budget");auto q=quote(S(reinterpret_cast<const char*>(p),len));v=quote(decoded_string(q));}
   }else if(present){
    if(c.type==Type::boolean)v=bit(data,i)?"true":"false";
    else{
     int w=width(c.type);uint64_t x=le(data+i*w,w);
     if(ints(c.type)){int64_t z=int64_t(x);if(signed_type(c.type)&&(x&(uint64_t(1)<<(w*8-1))))z-=int64_t(1)<<(w*8);v=std::to_string(z);}
     else if(c.type==Type::f32){uint32_t z=uint32_t(x);float f;std::memcpy(&f,&z,4);v=finite(f);}
     else{double f;std::memcpy(&f,&x,8);v=finite(f);}
    }
   }
   if(!present)v="null";
   size_t before=rows[i].size();rowadd(rows[i],c,v);total+=rows[i].size()-before;req(total<=outputcap,"decoded frame output budget");
  }
 }
 req(at==b.size(),"trailing frame bytes");for(auto&r:rows){r+='}';emit(r);}
}
}
void nqsv_text_decode(const NqsvLine&line,const NqsvEmit&emit){
 TextReader r;std::string s;uint64_t bytes=0;while(line(s)){bytes+=s.size()+1;req(bytes<=8ULL*1024*1024*1024,"decoded input budget");r.consume(s,emit);}req(!r.cols.empty(),"header required");
}
void nqsv_packed_decode(const std::string&path,const NqsvEmit&emit){
 std::ifstream f(path,std::ios::binary);req(bool(f),"cannot open packed file");unsigned char head[12];read_exact(f,head,12);
 req(std::memcmp(head,"NQSVB001",8)==0,"packed magic");size_t k=le(head+8,4);req(k>0&&k<=1048576,"schema length");
 std::string raw(k,'\0');read_exact(f,raw.data(),k);auto cols=schema(raw);uint64_t total=12+k;
 while(f.peek()!=std::char_traits<char>::eof()){
  unsigned char len[4];read_exact(f,len,4);size_t n=le(len,4);req(n>=4&&n<=framecap,"frame length");total+=4+n;req(total<=8ULL*1024*1024*1024,"packed input budget");
  std::vector<unsigned char>b(n);read_exact(f,b.data(),n);block(b,cols,emit);
 }
 req(!f.bad(),"packed read error");
}

namespace {
const char* type_name(Type t){switch(t){case Type::str:return "str";case Type::boolean:return "bool";case Type::u8:return "u8";case Type::u16:return "u16";case Type::u32:return "u32";case Type::i8:return "i8";case Type::i16:return "i16";case Type::i32:return "i32";case Type::f32:return "f32";case Type::f64:return "f64";}return "";}
std::string schema_bytes(const std::vector<Col>&cols){
 std::string s="[";
 for(auto&c:cols){if(s.size()>1)s+=',';s+="{\"name\":"+c.key+",\"type\":"+quote(type_name(c.type))+",\"nullable\":"+(c.nullable?"true":"false")+"}";}
 s+=']';return s;
}
std::vector<std::string> extract(const std::string&line,const std::vector<Col>&cols){
 std::string j(line.size()*3+16,'\0');size_t n=0;nqonl_error e{};
 req(!nqonl_decode_json((const uint8_t*)line.data(),line.size(),(uint8_t*)j.data(),j.size(),&n,&e),"invalid NQONL row");j.resize(n);
 simdjson::dom::parser parser;simdjson::padded_string padded(j);simdjson::dom::object obj;
 req(!parser.parse(padded).get_object().get(obj)&&obj.size()==cols.size(),"schema row width mismatch");
 std::vector<std::string> row;row.reserve(cols.size());
 for(auto&c:cols){
  simdjson::dom::element v;req(!obj[c.name].get(v),"missing schema column");
  if(v.is_null()){req(c.nullable,"unexpected null");row.emplace_back("null");}
  else if(c.type==Type::str){std::string_view x;req(!v.get_string().get(x),"expected string");row.push_back(quote(x));}
  else if(c.type==Type::boolean){bool x;req(!v.get_bool().get(x),"expected boolean");row.emplace_back(x?"true":"false");}
  else if(ints(c.type)){int64_t x;req(!v.get_int64().get(x)&&integer_range(x,c.type),"integer range");row.push_back(std::to_string(x));}
  else{double x;req(!v.get_double().get(x),"expected number");if(c.type==Type::f32)x=static_cast<float>(x);row.push_back(finite(x));}
 }
 return row;
}
void append_le(std::string& s,uint64_t v,int n){for(int i=0;i<n;++i)s+=char((v>>(8*i))&255);}
void emit_frame(const std::vector<std::vector<std::string>>& rows,const std::vector<Col>&cols,const NqsvEmit& emit){
 if(rows.empty())return;size_t n=rows.size(),bits=(n+7)/8;std::string p;append_le(p,n,4);
 auto setbit=[](std::string&b,size_t at,size_t i){b[at+i/8]=char((unsigned char)b[at+i/8]|(1u<<(i%8)));};
 for(size_t c=0;c<cols.size();++c){
  auto&col=cols[c];
  if(col.nullable){size_t at=p.size();p.resize(at+bits,'\0');for(size_t i=0;i<n;++i)if(rows[i][c]!="null")setbit(p,at,i);}
  if(col.type==Type::boolean){size_t at=p.size();p.resize(at+bits,'\0');for(size_t i=0;i<n;++i)if(rows[i][c]=="true")setbit(p,at,i);}
  else for(size_t i=0;i<n;++i){
   auto&v=rows[i][c];bool present=v!="null";
   if(col.type==Type::str){std::string s;if(present)s=decoded_string(v);append_le(p,s.size(),4);p+=s;}
   else if(ints(col.type)){append_le(p,present?uint64_t(integer(v)):0,width(col.type));}
   else{
    double d=0;if(present){std::istringstream in(v);in.imbue(std::locale::classic());in>>d;req(bool(in),"float parse");}
    if(col.type==Type::f32){float f=float(d);uint32_t x;std::memcpy(&x,&f,4);append_le(p,x,4);}
    else{uint64_t x;std::memcpy(&x,&d,8);append_le(p,x,8);}
   }
   req(p.size()<=framecap,"packed frame budget");
  }
 }
 std::string h;append_le(h,p.size(),4);emit(h);emit(p);
}
}
void nqsv_encode(const NqsvLine& line,const NqsvEmit& emit,const std::string& schema_path,bool packed){
 std::ifstream f(schema_path,std::ios::binary);req(bool(f),"schema file required");
 std::string s(1048577,'\0');f.read(s.data(),s.size());s.resize(size_t(f.gcount()));req(!f.bad()&&!s.empty()&&s.size()<=1048576,"schema budget");
 auto cols=schema(s);
 std::vector<std::vector<std::string>> batch;std::vector<std::string> prev;size_t groupbytes=0,count=0;uint64_t total=0;
 if(packed){s=schema_bytes(cols);std::string h="NQSVB001";append_le(h,s.size(),4);h+=s;emit(h);}
 else{
  std::string h="@schema",inherit="@inherit",delta="@delta";
  for(auto&c:cols){h+=" "+c.name+":"+type_name(c.type)+(c.nullable?"?":"");inherit+=" "+c.name;if(ints(c.type))delta+=" "+c.name;}
  h+="\n"+inherit+"\n";if(delta!="@delta")h+=delta+"\n";emit(h);
 }
 while(line(s)){
  total+=s.size()+1;req(total<=8ULL*1024*1024*1024,"input budget");auto row=extract(s,cols);
  if(packed){
   size_t sz=0;for(auto&v:row)sz+=v.size()+12;
   if(!batch.empty()&&(batch.size()>=1024||groupbytes+sz>32*1024*1024)){emit_frame(batch,cols,emit);batch.clear();groupbytes=0;}
   groupbytes+=sz;batch.push_back(std::move(row));
  }else{
   if(count&&count%1024==0){emit("@block\n");prev.clear();}
   std::string out;
   for(size_t i=0;i<row.size();++i){if(i)out+=' ';std::string v=row[i];
    if(!prev.empty()&&v==prev[i])v="~";
    else if(!prev.empty()&&ints(cols[i].type)&&v!="null"&&prev[i]!="null"){
     int64_t d=integer(v)-integer(prev[i]);std::string token="~"+std::string(d>=0?"+":"")+std::to_string(d);if(token.size()<v.size())v=token;
    }
    if(v=="true")v="1";else if(v=="false")v="0";
    out+=v;
   }
   req(out.size()<=cap,"NQSV row limit");out+='\n';emit(out);prev=std::move(row);
  }
  ++count;
 }
 if(packed)emit_frame(batch,cols,emit);
}
