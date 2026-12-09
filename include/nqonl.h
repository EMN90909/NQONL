/* SPDX-License-Identifier: Apache-2.0 */
#ifndef NQONL_H
#define NQONL_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* ABI 1: no allocation crosses boundary for core line functions.
 * Input/output must be disjoint. Return 0 success, negative error.
 * Written is required size on capacity error. */
typedef struct { int32_t code; size_t byte; } nqonl_error;
uint32_t nqonl_abi_version(void);
int nqonl_validate(const uint8_t*,size_t,nqonl_error*);
int nqonl_decode_json(const uint8_t*,size_t,uint8_t*,size_t,size_t*,nqonl_error*);
int nqonl_encode_json(const uint8_t*,size_t,uint8_t*,size_t,size_t*,nqonl_error*);

/* NQONLB / NQONLE Binary Container API (inside NQNX G1, schema_id 0x4E514F45) */
#define NQONL_BIN_NQONLB 1
#define NQONL_BIN_NQONLE 2

typedef enum {
    NQONLE_EFFORT_FAST = 1,      /* target 2x */
    NQONLE_EFFORT_BALANCED = 2,  /* target 4x */
    NQONLE_EFFORT_HIGH = 3,      /* target 8x */
    NQONLE_EFFORT_ULTRA = 4,     /* target 12x */
    NQONLE_EFFORT_EXTREME = 5    /* target 20x */
} nqonle_effort_t;

typedef enum {
    NQONLB_PROF_GENERAL = 0, /* Arbitrary nested objects */
    NQONLB_PROF_CHAT    = 1, /* Shared message structures and roles */
    NQONLB_PROF_CODE    = 2, /* Source-code text compression */
    NQONLB_PROF_MATH    = 3, /* Repeated mathematical structures */
    NQONLB_PROF_TEXT    = 4, /* Compressed document storage */
    NQONLB_PROF_TRAIN   = 5  /* Training metadata, token IDs & sample boundaries */
} nqonlb_profile_t;

typedef struct {
    uint32_t format_mode;      /* 1=NQONLB01, 2=NQONLE01 */
    uint32_t profile;          /* nqonlb_profile_t */
    uint32_t container_kind;   /* NQNX G1 (256) */
    uint32_t schema_id;        /* 0x4E514F45 ("NQOE") */
    uint64_t record_count;
    uint32_t block_count;
    uint32_t schema_keys;
    uint32_t shape_templates;
    uint32_t value_dict_entries;
    uint64_t total_bytes;
    uint64_t header_bytes;
    uint64_t schema_dict_bytes;
    uint64_t value_dict_bytes;
    uint64_t struct_stream_bytes;
    uint64_t numeric_stream_bytes;
    uint64_t content_stream_bytes;
    uint64_t index_bytes;
    uint64_t checksum_bytes;
    uint8_t compression_effort;
} nqonle_stats_t;

/* Encode newline-separated NQONL text records into NQONLB/NQONLE binary container */
int nqonle_encode_lines(
    const uint8_t *nqonl_bytes,
    size_t nqonl_len,
    nqonlb_profile_t profile,
    int mode,
    size_t block_records,
    uint8_t **out_buf,
    size_t *out_len,
    nqonle_stats_t *out_stats);

int nqonle_encode_lines_ex(
    const uint8_t *nqonl_bytes,
    size_t nqonl_len,
    nqonlb_profile_t profile,
    int mode,
    size_t block_records,
    nqonle_effort_t effort,
    uint8_t **out_buf,
    size_t *out_len,
    nqonle_stats_t *out_stats);

/* Decode all or a random-access range [start_rec, start_rec + max_recs) to canonical NQONL (or JSONL if as_json=1) */
int nqonle_decode_lines(
    const uint8_t *buf,
    size_t len,
    int as_json,
    uint8_t **out_text,
    size_t *out_len);

int nqonle_decode_range(
    const uint8_t *buf,
    size_t len,
    size_t start_rec,
    size_t max_recs,
    int as_json,
    uint8_t **out_text,
    size_t *out_len);

/* Direct NANAA training token extraction from NQONLB-Train / NQONLE records (no JSON intermediate!) */
int nqonle_extract_tokens_i64(
    const uint8_t *buf,
    size_t len,
    int64_t *out_tokens,
    size_t max_tokens,
    size_t *out_token_count,
    uint64_t *out_sample_offsets,
    size_t max_samples,
    size_t *out_sample_count);

int nqonle_inspect(const uint8_t *buf, size_t len, nqonle_stats_t *out_stats);
void nqonle_free(void *ptr);

#ifdef __cplusplus
}
#endif
#endif
