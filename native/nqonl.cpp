// SPDX-License-Identifier: Apache-2.0
#include "nqonl.h"
#include <array>
#include <cstring>
#include <string>
#include <string_view>
#include <stdexcept>
#include <limits>
#include <algorithm>
namespace {
using S=std::string_view;
constexpr size_t maxline=1048576,maxkeys=1024;
struct Failure{int code;size_t pos;};
bool digit(unsigned char c){return c>='0'&&c<='9';}
bool letter(unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';}
bool keychar(unsigned char c){return letter(c)||digit(c)||c=='-'||c=='.';}
bool ws(unsigned char c){return c==' '||c=='\t';}
bool reserved(S s){return s=="true"||s=="false"||s=="null";}
bool number(S s){
 size_t i=0,n=s.size();if(i<n&&s[i]=='-')++i;
 if(i==n||!digit(s[i]))return false;
 if(s[i]=='0')++i;else while(i<n&&digit(s[i]))++i;
 if(i<n&&s[i]=='.'){++i;size_t a=i;while(i<n&&digit(s[i]))++i;if(i==a)return false;}
 if(i<n&&(s[i]=='e'||s[i]=='E')){++i;if(i<n&&(s[i]=='+'||s[i]=='-'))++i;size_t a=i;while(i<n&&digit(s[i]))++i;if(i==a)return false;}
 return i==n;
}
bool scalar_space(uint32_t v){return v<=32||v==127||(v>=128&&v<=160)||v==5760||(v>=8192&&v<=8202)||v==8232||v==8233||v==8239||v==8287||v==12288;}
bool atom_ascii(unsigned char c){return c>32&&c!=127&&c!='='&&c!='{'&&c!='}'&&c!='['&&c!=']'&&c!=','&&c!='"'&&c!='\\';}
uint32_t scalar(S s,size_t& i){
 size_t a=i;unsigned char c=s[i++];if(c<128)return c;
 unsigned count;uint32_t v;
 if(c>=194&&c<=223){count=1;v=c&31;}else if(c>=224&&c<=239){count=2;v=c&15;}else if(c>=240&&c<=244){count=3;v=c&7;}else throw Failure{-1,a};
 if(s.size()-i<count)throw Failure{-1,a};
 for(unsigned k=0;k<count;++k){unsigned char b=s[i++];if((b&192)!=128)throw Failure{-1,a};v=(v<<6)|(b&63);}
 if((count==2&&v<2048)||(count==3&&v<65536)||(v>=0xd800&&v<=0xdfff)||v>0x10ffff)throw Failure{-1,a};
 return v;
}
void utf8(std::string& out,uint32_t v){
 if(v<128)out+=char(v);
 else if(v<2048){out+=char(192|(v>>6));out+=char(128|(v&63));}
 else if(v<65536){out+=char(224|(v>>12));out+=char(128|((v>>6)&63));out+=char(128|(v&63));}
 else{out+=char(240|(v>>18));out+=char(128|((v>>12)&63));out+=char(128|((v>>6)&63));out+=char(128|(v&63));}
}
unsigned hex4(S s,size_t& i){
 if(s.size()-i<4)throw Failure{-1,i};
 unsigned v=0;for(int k=0;k<4;++k){unsigned char c=s[i++];unsigned h=digit(c)?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:99;if(h>15)throw Failure{-1,i-1};v=v*16+h;}return v;
}
uint32_t escape(S s,size_t& i){
 if(i==s.size())throw Failure{-1,i};char c=s[i++];
 switch(c){case '"':case '\\':case '/':return c;case 'b':return 8;case 'f':return 12;case 'n':return 10;case 'r':return 13;case 't':return 9;case 'u':{unsigned v=hex4(s,i);if(v>=0xd800&&v<=0xdbff){if(s.size()-i<2||s[i]!='\\'||s[i+1]!='u')throw Failure{-1,i};i+=2;unsigned l=hex4(s,i);if(l<0xdc00||l>0xdfff)throw Failure{-1,i};return 0x10000+((v-0xd800)<<10)+(l-0xdc00);}if(v>=0xdc00&&v<=0xdfff)throw Failure{-1,i};return v;}default:throw Failure{-1,i-1};}
}
struct Quoted {S raw;bool escaped;};
struct Key {const char* data;size_t len;bool escaped; Key()=default; Key(S s,bool e):data(s.data()),len(s.size()),escaped(e){} S raw() const{return S(data,len);} };
std::string unescape(S s){std::string o;o.reserve(s.size());for(size_t i=0;i<s.size();){if(s[i]=='\\'){++i;utf8(o,escape(s,i));}else{o+=s[i++];}}return o;}
bool equal(Key a,Key b){
 if(!a.escaped&&!b.escaped)return a.raw()==b.raw();
 if(a.raw()==b.raw()&&a.escaped==b.escaped)return true;
 return (a.escaped?unescape(a.raw()):std::string(a.raw()))==(b.escaped?unescape(b.raw()):std::string(b.raw()));
}
bool safe_atom(S s){if(s.empty()||reserved(s)||number(s))return false;for(size_t i=0;i<s.size();){if((unsigned char)s[i]<128){if(!atom_ascii(s[i++]))return false;}else if(scalar_space(scalar(s,i)))return false;}return true;}
bool safe_key(S s){if(s.empty()||!letter(s[0]))return false;for(char c:s)if(!keychar(c))return false;return true;}
struct Writer{
 uint8_t* out;size_t cap,n=0;bool emit;
 void add(S s){if(!emit)return;if(n<=cap&&s.size()<=cap-n&&s.size())std::memcpy(out+n,s.data(),s.size());n+=s.size();}
 void ch(char c){if(!emit)return;if(n<cap)out[n]=uint8_t(c);++n;}
 void quoted(S s){ch('"');add(s);ch('"');}
 void json_string(S s){
  ch('"');for(unsigned char c:s){switch(c){case '"':add("\\\"");break;case '\\':add("\\\\");break;case '\n':add("\\n");break;case '\r':add("\\r");break;case '\t':add("\\t");break;case '\b':add("\\b");break;case '\f':add("\\f");break;default:if(c<32){constexpr char hex[]="0123456789abcdef";add("\\u00");ch(hex[c>>4]);ch(hex[c&15]);}else ch(char(c));}}ch('"');
 }
};
struct Parser{
 S s;size_t i=0,used=0;bool json;Writer& w;Key keys[maxkeys];
 Parser(S input,bool j,Writer& out):s(input),json(j),w(out){}
 [[noreturn]] void fail(int code=-1){throw Failure{code,i};}
 char peek()const{return i<s.size()?s[i]:0;}
 bool skip(){size_t a=i;while(i<s.size()&&ws(s[i]))++i;return i>a;}
 Quoted quote(){
  if(peek()!='"')fail();size_t a=++i;bool esc=false;
  while(i<s.size()){
   unsigned char c=s[i];
   if(c=='"'){S raw=s.substr(a,i-a);++i;return {raw,esc};}
   if(c<32)fail();
   if(c=='\\'){esc=true;++i;(void)escape(s,i);}
   else if(c>=128)(void)scalar(s,i);
   else ++i;
  }fail();
 }
 S atom(){
  size_t a=i;
  while(i<s.size()){
   unsigned char c=s[i];if(c<128){if(!atom_ascii(c))break;++i;}
   else{size_t j=i;auto v=scalar(s,j);if(scalar_space(v))break;i=j;}
  }
  if(i==a)fail();return s.substr(a,i-a);
 }
 void str(Quoted q,bool key){
  if(!json){w.quoted(q.raw);return;}
  if(!w.emit)return;
  if(!q.escaped){if(key?safe_key(q.raw):safe_atom(q.raw))w.add(q.raw);else w.quoted(q.raw);return;}
  std::string decoded=unescape(q.raw);
  if(key?safe_key(decoded):safe_atom(decoded))w.add(decoded);else w.json_string(decoded);
 }
 void value(unsigned depth){
  if(depth>32)fail(-3);
  char c=peek();if(c=='"'){str(quote(),false);return;}
  if(c=='{'){object(depth,true);return;}
  if(c=='['){array(depth);return;}
  S a=atom();bool n=number(a),r=reserved(a);
  if(n&&a.size()>4096)fail(-3);
  if(json&&!n&&!r)fail();
  if(!json&&!n&&!r)w.quoted(a);else w.add(a);
 }
 void array(unsigned depth){
  ++i;w.ch('[');skip();if(peek()==']'){++i;w.ch(']');return;}
  while(true){
   value(depth+1);bool sep=skip();if(peek()==']'){++i;w.ch(']');return;}
   if(json){if(peek()!=',')fail();++i;skip();}else if(!sep)fail();
   w.ch(json?' ':',');
  }
 }
 void object(unsigned depth,bool braced){
  size_t scope=used,count=0;
  bool emitbraces=!json||depth>0;
  if(braced)++i;skip();
  if(braced&&peek()=='}'){++i;w.add("{}");return;}
  if(emitbraces)w.ch('{');
  while(true){
   if(i==s.size())fail();
   if(count++)w.ch(json?' ':',');
   Key k;
   if(peek()=='"'){auto q=quote();k={q.raw,q.escaped};str(q,true);}
   else{
    if(json||!letter(peek()))fail();size_t a=i++;while(i<s.size()&&keychar(s[i]))++i;
    k={s.substr(a,i-a),false};w.quoted(k.raw());
   }
   for(size_t j=scope;j<used;++j)if(equal(k,keys[j]))fail(-4);
   if(used==maxkeys)fail(-3);keys[used++]=k;
   skip();if(peek()!=(json?':':'='))fail();++i;skip();w.ch(json?'=':':');
   value(depth+1);bool sep=skip();
   if(braced&&peek()=='}'){++i;break;}
   if(!braced&&i==s.size())break;
   if(json){if(peek()!=',')fail();++i;skip();}else if(!sep)fail();
  }
  used=scope;if(emitbraces)w.ch('}');
 }
 void run(){
  if(s.empty()||s.size()>maxline)fail(-3);
  if(s.size()>=3&&s.substr(0,3)=="\xef\xbb\xbf")fail();
  skip();if(json){if(peek()!='{')fail();object(0,true);}
  else if(peek()=='{'){++i;skip();if(peek()!='}')fail();++i;w.add("{}");}
  else object(0,false);
  skip();if(i!=s.size())fail();
 }
};

// ASCII-only validation fast path. Any unsupported shape falls back to the
// complete strict parser; true is returned only after full grammar validation.
constexpr auto ascii_flags(){
 std::array<unsigned char,256> t{};
 for(unsigned i=0;i<128;++i){
  bool l=(i>='a'&&i<='z')||(i>='A'&&i<='Z')||i=='_';
  bool k=l||(i>='0'&&i<='9')||i=='-'||i=='.';
  bool a=i>32&&i!=127&&i!='='&&i!='{'&&i!='}'&&i!='['&&i!=']'&&i!=','&&i!='"'&&i!='\\';
  t[i]=(l?1:0)|(k?2:0)|(a?4:0);
 }return t;
}
constexpr auto flags=ascii_flags();
inline void fws(const char*&p,const char*e){while(p<e&&(*p==' '||*p=='\t'))++p;}
inline bool fquote(const char*&p,const char*e){
 ++p;
 while(p<e){
  unsigned char c=*p++;
  if(c=='"')return true;
  if(c<32||c>=128||c=='\\')return false;
 }
 return false;
}
bool fvalue(const char*&p,const char*e,unsigned depth);
bool fobject(const char*&p,const char*e,unsigned depth,bool nested){
 if(depth>32)return false;
 if(nested)++p;
 fws(p,e);
 if(nested&&p<e&&*p=='}'){++p;return true;}
 struct Span{const char*p;size_t n;};
 Span seen[16];unsigned count=0;
 while(p<e){
  if(count==16||!(flags[(unsigned char)*p]&1))return false;
  const char*k=p++;while(p<e&&(flags[(unsigned char)*p]&2))++p;
  size_t n=size_t(p-k);
  for(unsigned j=0;j<count;++j)if(n==seen[j].n&&!std::memcmp(k,seen[j].p,n))return false;
  seen[count++]={k,n};
  fws(p,e);if(p==e||*p!='=')return false;++p;fws(p,e);
  if(!fvalue(p,e,depth+1))return false;
  const char*before=p;fws(p,e);
  if(nested&&p<e&&*p=='}'){++p;return true;}
  if(!nested&&p==e)return true;
  if(p==before)return false;
 }
 return false;
}
bool fvalue(const char*&p,const char*e,unsigned depth){
 if(p==e||depth>32)return false;
 if(*p=='"')return fquote(p,e);
 if(*p=='{')return fobject(p,e,depth,true);
 if(*p=='['){
  ++p;fws(p,e);if(p<e&&*p==']'){++p;return true;}
  while(p<e){
   if(!fvalue(p,e,depth+1))return false;
   const char*before=p;fws(p,e);
   if(p<e&&*p==']'){++p;return true;}
   if(p==before)return false;
  }return false;
 }
 const char*a=p;while(p<e&&(flags[(unsigned char)*p]&4))++p;
 return p!=a&&p-a<=4096;
}
bool fast_ascii(const uint8_t*data,size_t n){
 if(!data||!n||n>maxline)return false;
 const char*p=reinterpret_cast<const char*>(data),*e=p+n;fws(p,e);
 if(p==e)return false;
 if(*p=='{'){++p;fws(p,e);if(p==e||*p!='}')return false;++p;fws(p,e);return p==e;}
 return fobject(p,e,0,false)&&p==e;
}


// Fast JSON projection: known-safe output capacity, one ASCII pass, no
// intermediate strings. The complete parser handles all rejected shapes.
inline void qcopy(char*&o,const char*a,size_t n){std::memcpy(o,a,n);o+=n;}
inline void qquoted(char*&o,const char*a,size_t n){*o++='"';qcopy(o,a,n);*o++='"';}
bool pvalue(const char*&p,const char*e,unsigned depth,char*&o);
bool pobject(const char*&p,const char*e,unsigned depth,bool nested,char*&o){
 if(depth>32)return false;
 if(nested)++p;
 *o++='{';fws(p,e);
 if(nested&&p<e&&*p=='}'){++p;*o++='}';return true;}
 struct Span{const char*p;size_t n;};
 Span seen[16];unsigned count=0;
 while(p<e){
  if(count==16||!(flags[(unsigned char)*p]&1))return false;
  const char*k=p++;while(p<e&&(flags[(unsigned char)*p]&2))++p;
  size_t n=size_t(p-k);
  for(unsigned j=0;j<count;++j)if(n==seen[j].n&&!std::memcmp(k,seen[j].p,n))return false;
  if(count)*o++=',';
  seen[count++]={k,n};qquoted(o,k,n);
  fws(p,e);if(p==e||*p!='=')return false;++p;*o++=':';fws(p,e);
  if(!pvalue(p,e,depth+1,o))return false;
  const char*before=p;fws(p,e);
  if(nested&&p<e&&*p=='}'){++p;*o++='}';return true;}
  if(!nested&&p==e){*o++='}';return true;}
  if(p==before)return false;
 }
 return false;
}
bool pvalue(const char*&p,const char*e,unsigned depth,char*&o){
 if(p==e||depth>32)return false;
 if(*p=='"'){const char*a=p;if(!fquote(p,e))return false;qcopy(o,a,size_t(p-a));return true;}
 if(*p=='{')return pobject(p,e,depth,true,o);
 if(*p=='['){
  ++p;*o++='[';fws(p,e);if(p<e&&*p==']'){++p;*o++=']';return true;}
  while(p<e){
   if(!pvalue(p,e,depth+1,o))return false;
   const char*before=p;fws(p,e);
   if(p<e&&*p==']'){++p;*o++=']';return true;}
   if(p==before||p==e)return false;*o++=',';
  }return false;
 }
 const char*a=p;while(p<e&&(flags[(unsigned char)*p]&4))++p;
 size_t n=size_t(p-a);if(!n||n>4096)return false;
 bool raw=(digit(*a)||*a=='-')?number(S(a,n)):reserved(S(a,n));
 if(raw)qcopy(o,a,n);else qquoted(o,a,n);
 return true;
}
bool fast_projection(const uint8_t*data,size_t n,uint8_t*out,size_t cap,size_t*written){
 // On every successful output, three times input length plus fixed framing
 // covers all inserted quotes and delimiters, including one-character atoms.
 // Rejected paths cannot emit more than the same bound.
 if(!data||!out||!written||!n||n>maxline||cap<n*3+16)return false;
 const char*p=reinterpret_cast<const char*>(data),*e=p+n;fws(p,e);
 char*o=reinterpret_cast<char*>(out),*base=o;
 if(p==e)return false;
 if(*p=='{'){++p;fws(p,e);if(p==e||*p!='}')return false;++p;fws(p,e);if(p!=e)return false;*o++='{';*o++='}';}
 else if(!pobject(p,e,0,false,o)||p!=e)return false;
 *written=size_t(o-base);return true;
}

int process(const uint8_t* in,size_t n,uint8_t* out,size_t cap,size_t* written,nqonl_error* err,bool json,bool emit){
 if(written)*written=0;if(err)*err={0,0};
 if((!in&&n)||(!out&&cap)||(emit&&!written)){if(err)*err={-1,0};return -1;}
 try{
  Writer w{out,cap,0,emit};
  Parser p(S(in?reinterpret_cast<const char*>(in):"",n),json,w);
  p.run();if(written)*written=w.n;
  if(json&&w.n>maxline)throw Failure{-3,n};
  if(emit&&w.n>cap)throw Failure{-2,n};
  return 0;
 }catch(Failure f){if(err)*err={f.code,f.pos};return f.code;}
 catch(...){if(err)*err={-3,0};return -3;}
}
}
extern "C" uint32_t nqonl_abi_version(){return 1;}
extern "C" int nqonl_validate(const uint8_t* d,size_t n,nqonl_error* e){if(fast_ascii(d,n)){if(e)*e={0,0};return 0;}return process(d,n,nullptr,0,nullptr,e,false,false);}
extern "C" int nqonl_decode_json(const uint8_t* d,size_t n,uint8_t* o,size_t c,size_t* w,nqonl_error* e){if(fast_projection(d,n,o,c,w)){if(e)*e={0,0};return 0;}return process(d,n,o,c,w,e,false,true);}
extern "C" int nqonl_encode_json(const uint8_t* d,size_t n,uint8_t* o,size_t c,size_t* w,nqonl_error* e){return process(d,n,o,c,w,e,true,true);}
