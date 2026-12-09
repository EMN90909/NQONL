// SPDX-License-Identifier: Apache-2.0
#include "nqonl.h"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

static double ms_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

static void test_chat_50k_records() {
    const size_t N = 50000;
    std::string raw;
    raw.reserve(N * 96);
    for (size_t i = 0; i < N; ++i) {
        raw += "id=";
        raw += std::to_string(i + 1);
        raw += " messages=[{role=user content=\"What is ";
        raw += std::to_string((i % 97) + 1);
        raw += "+1?\"} {role=assistant content=\"";
        raw += std::to_string((i % 97) + 2);
        raw += "\"}]\n";
    }

    uint8_t *bin_lb = nullptr, *bin_le = nullptr;
    size_t len_lb = 0, len_le = 0;
    nqonle_stats_t st_lb{}, st_le{};

    auto t0 = std::chrono::steady_clock::now();
    assert(nqonle_encode_lines(reinterpret_cast<const uint8_t *>(raw.data()), raw.size(),
                               NQONLB_PROF_CHAT, NQONL_BIN_NQONLB, 4096, &bin_lb, &len_lb, &st_lb) == 0);
    double enc_lb = ms_since(t0);

    t0 = std::chrono::steady_clock::now();
    assert(nqonle_encode_lines_ex(reinterpret_cast<const uint8_t *>(raw.data()), raw.size(),
                                  NQONLB_PROF_CHAT, NQONL_BIN_NQONLE, 4096,
                                  NQONLE_EFFORT_EXTREME, &bin_le, &len_le, &st_le) == 0);
    assert(st_le.compression_effort == NQONLE_EFFORT_EXTREME);
    double enc_le = ms_since(t0);

    uint8_t *dec_nq = nullptr, *dec_js = nullptr, *rng = nullptr;
    size_t dec_nq_len = 0, dec_js_len = 0, rng_len = 0;

    t0 = std::chrono::steady_clock::now();
    assert(nqonle_decode_lines(bin_le, len_le, 0, &dec_nq, &dec_nq_len) == 0);
    double dec_ms = ms_since(t0);

    assert(dec_nq_len == raw.size() && memcmp(dec_nq, raw.data(), raw.size()) == 0);

    t0 = std::chrono::steady_clock::now();
    assert(nqonle_decode_lines(bin_le, len_le, 1, &dec_js, &dec_js_len) == 0);
    double dec_json_ms = ms_since(t0);

    /* Random-access Anchor block seek: decode records [40000, 40005) */
    assert(nqonle_decode_range(bin_le, len_le, 40000, 5, 0, &rng, &rng_len) == 0);
    std::string rng_s(reinterpret_cast<const char *>(rng), rng_len);
    assert(rng_s.find("id=40001 ") == 0);
    assert(rng_s.find("id=40005 ") != std::string::npos);

    printf("=== 50,000 Chat Conversations Benchmark ===\n");
    printf("NQONL raw=%zu bytes, JSONL=%zu bytes\n", raw.size(), dec_js_len);
    printf("NQONLB01 total=%zu bytes (ratio %.2fx vs NQONL, %.2fx vs JSONL, enc=%.2f ms)\n",
           len_lb, (double)raw.size() / (double)len_lb, (double)dec_js_len / (double)len_lb, enc_lb);
    printf("NQONLE01 total=%zu bytes (ratio %.2fx vs NQONL, %.2fx vs JSONL, enc=%.2f ms, dec=%.2f ms, dec_json=%.2f ms)\n",
           len_le, (double)raw.size() / (double)len_le, (double)dec_js_len / (double)len_le, enc_le, dec_ms, dec_json_ms);
    printf("NQONLE01 breakdown: hdr=%llu sch=%llu val=%llu struct=%llu num=%llu content=%llu idx=%llu csum=%llu (keys=%u shapes=%u vals=%u)\n",
           (unsigned long long)st_le.header_bytes, (unsigned long long)st_le.schema_dict_bytes,
           (unsigned long long)st_le.value_dict_bytes, (unsigned long long)st_le.struct_stream_bytes,
           (unsigned long long)st_le.numeric_stream_bytes, (unsigned long long)st_le.content_stream_bytes,
           (unsigned long long)st_le.index_bytes, (unsigned long long)st_le.checksum_bytes,
           st_le.schema_keys, st_le.shape_templates, st_le.value_dict_entries);

    assert(len_le < raw.size() / 20); /* At least 20x compression on 50k conversations! */

    /* Tamper check must reject corruption via FNV-1a-64 / SHA-256 */
    bin_le[len_le - 50] ^= 0x42;
    nqonle_stats_t bad{};
    assert(nqonle_inspect(bin_le, len_le, &bad) != 0);

    nqonle_free(bin_lb); nqonle_free(bin_le);
    nqonle_free(dec_nq); nqonle_free(dec_js); nqonle_free(rng);
}

static void test_all_6_profiles_and_nanaa_tokens() {
    struct Case { nqonlb_profile_t prof; const char *data; };
    Case cases[6] = {
        {NQONLB_PROF_GENERAL, "a=1 b=true c=\"true\" d={x=null y=[1 2 3.5]}\n"},
        {NQONLB_PROF_CHAT,    "id=1 messages=[{role=user content=\"Hi there\"} {role=assistant content=\"Hello world!\"}]\n"},
        {NQONLB_PROF_CODE,    "id=1 path=src/main.noqeri lang=noqeri code=\"export function add(a: i64, b: i64): i64 { return a + b }\"\n"},
        {NQONLB_PROF_MATH,    "id=1 problem=\"Solve 2x=6\" steps=[\"x=6/2\" \"x=3\"] answer=3\n"},
        {NQONLB_PROF_TEXT,    "id=1 title=Doc text=\"BitNet 1.58 ternary quantization stores {-1,0,+1}.\" lang=en\n"},
        {NQONLB_PROF_TRAIN,   "id=1 tokens=[101 102 103 104 105] labels=[102 103 104 105 2]\n"
                              "id=2 tokens=[201 202 203] labels=[202 203 2]\n"}
    };

    for (const auto &c : cases) {
        uint8_t *buf = nullptr; size_t blen = 0; nqonle_stats_t st{};
        assert(nqonle_encode_lines(reinterpret_cast<const uint8_t *>(c.data), strlen(c.data),
                                   c.prof, NQONL_BIN_NQONLE, 64, &buf, &blen, &st) == 0);
        uint8_t *dec = nullptr; size_t dlen = 0;
        assert(nqonle_decode_lines(buf, blen, 0, &dec, &dlen) == 0);
        if (dlen != strlen(c.data) || memcmp(dec, c.data, dlen) != 0) {
            std::cerr << "Mismatch prof=" << c.prof << "\nEXP: " << c.data << "GOT: " << std::string((char*)dec, dlen) << "\n";
            assert(false);
        }

        if (c.prof == NQONLB_PROF_TRAIN) {
            int64_t toks[32]; uint64_t offs[4];
            size_t tcnt = 0, scnt = 0;
            assert(nqonle_extract_tokens_i64(buf, blen, toks, 32, &tcnt, offs, 4, &scnt) == 0);
            assert(scnt == 2 && tcnt == 8 && offs[0] == 0 && offs[1] == 5);
            assert(toks[0] == 101 && toks[4] == 105 && toks[5] == 201 && toks[7] == 203);
        }
        nqonle_free(dec);
        nqonle_free(buf);
    }
    printf("All 6 NQONLB/NQONLE profiles + direct NANAA token extraction passed!\n");
}

int main() {
    test_all_6_profiles_and_nanaa_tokens();
    test_chat_50k_records();
    return 0;
}
