/* SPDX-License-Identifier: Apache-2.0 */
#ifndef NQONL_H
#define NQONL_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* ABI 1: no allocation crosses boundary. Input/output must be disjoint.
 * Return 0 success, negative error. Written is required size on capacity error.
 * Diagnostic byte is relative to record. Buffers may be null only at zero length. */
typedef struct { int32_t code; size_t byte; } nqonl_error;
uint32_t nqonl_abi_version(void);
int nqonl_validate(const uint8_t*,size_t,nqonl_error*);
int nqonl_decode_json(const uint8_t*,size_t,uint8_t*,size_t,size_t*,nqonl_error*);
int nqonl_encode_json(const uint8_t*,size_t,uint8_t*,size_t,size_t*,nqonl_error*);
#ifdef __cplusplus
}
#endif
#endif
