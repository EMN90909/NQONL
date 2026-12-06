/* SPDX-License-Identifier: Apache-2.0
 * Adapter for this compiler revision's emitted C11 functions. The uint64_t
 * descriptor is PRIVATE to this build, never part of public ABI v1. */
#include "nqonl.h"
#include <stdlib.h>
#include <stdint.h>
extern uint64_t nqonl_validate_record(uint64_t);
extern uint64_t nqonl_to_json(uint64_t,uint64_t);
extern uint64_t nqonl_from_json(uint64_t,uint64_t);
typedef uint64_t (*codec)(uint64_t,uint64_t);
static uint64_t desc(uint64_t d[2],const void*p,size_t n){d[0]=(uint64_t)(uintptr_t)p;d[1]=n;return (uint64_t)(uintptr_t)d;}
static int finish(int status,nqonl_error* e){if(e){e->code=status;e->byte=0;}return status;}
uint32_t nqonl_abi_version(void){return 1;}
int nqonl_validate(const uint8_t*p,size_t n,nqonl_error*e){
 if(!p&&n)return finish(-1,e);
 if(!n||n>1048576)return finish(-3,e);
 uint64_t d[2];return finish((int)(int64_t)nqonl_validate_record(desc(d,p,n)),e);
}
static int convert(codec fn,const uint8_t*p,size_t n,uint8_t*out,size_t cap,size_t*written,nqonl_error*e){
 if(written)*written=0;
 if((!p&&n)||(!out&&cap)||!written)return finish(-1,e);
 if(!n||n>1048576)return finish(-3,e);
 uint64_t a[2],b[2];
 int64_t r=(int64_t)fn(desc(a,p,n),desc(b,out,cap));
 if(r>=0){*written=(size_t)r;return finish(0,e);}
 if(r!=-2)return finish((int)r,e);
 size_t bound=n*3+16;uint8_t* tmp=malloc(bound);
 if(!tmp)return finish(-3,e);
 r=(int64_t)fn(desc(a,p,n),desc(b,tmp,bound));free(tmp);
 if(r>=0){*written=(size_t)r;return finish(-2,e);}
 return finish((int)r,e);
}
int nqonl_decode_json(const uint8_t*p,size_t n,uint8_t*out,size_t cap,size_t*w,nqonl_error*e){return convert(nqonl_to_json,p,n,out,cap,w,e);}
int nqonl_encode_json(const uint8_t*p,size_t n,uint8_t*out,size_t cap,size_t*w,nqonl_error*e){return convert(nqonl_from_json,p,n,out,cap,w,e);}
