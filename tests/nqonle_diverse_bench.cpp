// SPDX-License-Identifier: Apache-2.0
#include "nqonl.h"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static double ms_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

static std::string gen_diverse_conversations(size_t n) {
    static const char *topics[] = {
        "memory safety in systems compilers", "quantized matrix multiplication",
        "distributed consensus protocols", "differential privacy guarantees",
        "cache-oblivious B-tree layouts", "adaptive entropy coding",
        "zero-copy IPC ring buffers", "SIMD register allocation"
    };
    static const char *roles[] = {"system", "user", "assistant"};
    std::string out;
    out.reserve(n * 220);
    uint32_t rng = 0x13579BDFU;
    for (size_t i = 0; i < n; ++i) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const char *t = topics[rng % 8];
        int turns = 2 + (int)(rng % 3);
        out += "id=" + std::to_string(i + 1) + " temp=0." + std::to_string(1 + (rng % 9)) + " messages=[";
        for (int k = 0; k < turns; ++k) {
            if (k) out += ' ';
            const char *r = roles[(k + (rng & 1)) % 3];
            out += "{role=" + std::string(r) + " content=\"Turn " + std::to_string(k + 1) +
                   " (" + std::to_string(rng ^ (uint32_t)(i * 31 + k)) + "): Explain " + t +
                   " with concrete bounds.\"}";
        }
        out += "]\n";
    }
    return out;
}

static std::string gen_diverse_source_code(size_t n) {
    static const char *langs[] = {"noqeri", "c", "rust", "zig", "python"};
    static const char *ops[] = {"+", "-", "*", "^"};
    std::string out;
    out.reserve(n * 180);
    uint32_t rng = 0x2468ACE0U;
    for (size_t i = 0; i < n; ++i) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const char *lang = langs[rng % 5];
        const char *op = ops[(rng >> 4) & 3];
        out += "id=" + std::to_string(i + 1) + " lang=" + lang +
               " path=src/mod_" + std::to_string(i % 250) + "/fn_" + std::to_string(rng & 0xFFF) + ".noqeri" +
               " code=\"export function kernel_" + std::to_string(i) + "(x: i64, y: i64): i64 { return (x " +
               op + " y) + " + std::to_string((rng % 997) + 1) + " }\"\n";
    }
    return out;
}

static std::string gen_diverse_math(size_t n) {
    static const char *domains[] = {"algebra", "calculus", "geometry", "number_theory"};
    std::string out;
    out.reserve(n * 180);
    uint32_t rng = 0xDEADBEEFU;
    for (size_t i = 0; i < n; ++i) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        int a = 2 + (int)(rng % 47);
        int b = 1 + (int)((rng >> 6) % 100);
        int x = 1 + (int)((rng >> 12) % 50);
        int rhs = a * x + b;
        out += "id=" + std::to_string(i + 1) + " domain=" + domains[rng & 3] +
               " problem=\"Solve " + std::to_string(a) + "x + " + std::to_string(b) + " = " + std::to_string(rhs) + "\"" +
               " steps=[\"" + std::to_string(a) + "x = " + std::to_string(rhs - b) + "\" \"x = " + std::to_string(x) + "\"]" +
               " answer=" + std::to_string(x) + "\n";
    }
    return out;
}

static std::string gen_diverse_natural_language(size_t n) {
    static const char *langs[] = {"en", "fr", "es", "de"};
    static const char *subjects[] = {
        "Columnar compression", "Neural quantization", "Compiler verification",
        "Streaming telemetry", "Bounded memory arenas", "Deterministic builds"
    };
    std::string out;
    out.reserve(n * 210);
    uint32_t rng = 0x98765432U;
    for (size_t i = 0; i < n; ++i) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const char *subj = subjects[rng % 6];
        out += "id=" + std::to_string(i + 1) + " lang=" + langs[(rng >> 3) & 3] +
               " title=\"" + std::string(subj) + " Note #" + std::to_string(i + 1) + "\"" +
               " text=\"Observation " + std::to_string(rng) + ": " + subj +
               " reduces memory bandwidth by " + std::to_string(10 + (rng % 85)) + "% under realistic variance.\"\n";
    }
    return out;
}

static void bench_corpus(const char *name, nqonlb_profile_t prof, const std::string &raw) {
    uint8_t *lb = nullptr, *le = nullptr, *dec = nullptr, *js = nullptr;
    size_t llb = 0, lle = 0, dlen = 0, jlen = 0;
    nqonle_stats_t slb{}, sle{};

    auto t0 = std::chrono::steady_clock::now();
    assert(nqonle_encode_lines(reinterpret_cast<const uint8_t *>(raw.data()), raw.size(),
                               prof, NQONL_BIN_NQONLB, 2048, &lb, &llb, &slb) == 0);
    double enc_lb = ms_since(t0);

    t0 = std::chrono::steady_clock::now();
    assert(nqonle_encode_lines(reinterpret_cast<const uint8_t *>(raw.data()), raw.size(),
                               prof, NQONL_BIN_NQONLE, 2048, &le, &lle, &sle) == 0);
    double enc_le = ms_since(t0);

    t0 = std::chrono::steady_clock::now();
    assert(nqonle_decode_lines(le, lle, 0, &dec, &dlen) == 0);
    double dec_ms = ms_since(t0);
    assert(dlen == raw.size() && memcmp(dec, raw.data(), dlen) == 0);

    assert(nqonle_decode_lines(le, lle, 1, &js, &jlen) == 0);
    printf("%-18s | nqonl=%7zu B | jsonl=%7zu B | NQONLB=%6zu B (%.2fx, %.1fms) | NQONLE=%6zu B (%.2fx vs JSONL, enc=%.1fms dec=%.1fms)\n",
           name, raw.size(), jlen, llb, (double)raw.size() / llb, enc_lb,
           lle, (double)jlen / lle, enc_le, dec_ms);

    nqonle_free(lb); nqonle_free(le); nqonle_free(dec); nqonle_free(js);
}

static void fuzz_nqonle_containers() {
    std::string sample = gen_diverse_conversations(64);
    uint8_t *le = nullptr; size_t lle = 0;
    assert(nqonle_encode_lines(reinterpret_cast<const uint8_t *>(sample.data()), sample.size(),
                               NQONLB_PROF_CHAT, NQONL_BIN_NQONLE, 32, &le, &lle, nullptr) == 0);

    nqonle_stats_t st{};
    uint8_t *dec = nullptr; size_t dlen = 0;

    /* 1. Every prefix truncation 0..min(lle, 400) and tail chops */
    for (size_t tr = 0; tr < (lle < 400 ? lle : 400); ++tr) {
        assert(nqonle_inspect(le, tr, &st) != 0);
        assert(nqonle_decode_lines(le, tr, 0, &dec, &dlen) != 0);
    }
    for (size_t tail = 1; tail <= 16 && tail < lle; ++tail) {
        assert(nqonle_inspect(le, lle - tail, &st) != 0);
    }

    /* 2. Deterministic byte-flip fuzzing */
    std::vector<uint8_t> mut(lle);
    uint32_t rng = 0xFACEB00CU;
    for (int i = 0; i < 256; ++i) {
        memcpy(mut.data(), le, lle);
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        mut[rng % lle] ^= (uint8_t)((rng >> 8) | 1U);
        (void)nqonle_inspect(mut.data(), lle, &st);
        if (nqonle_decode_lines(mut.data(), lle, 0, &dec, &dlen) == 0) {
            nqonle_free(dec);
            dec = nullptr;
        }
    }

    nqonle_free(le);
    printf("NQONLE truncation & 256-mutation fuzz suite passed cleanly!\n");
}

int main() {
    printf("=== Diverse Non-Identical Corpus Baseline (4,000 records per corpus) ===\n");
    bench_corpus("conversations",    NQONLB_PROF_CHAT, gen_diverse_conversations(4000));
    bench_corpus("source_code",      NQONLB_PROF_CODE, gen_diverse_source_code(4000));
    bench_corpus("mathematics",      NQONLB_PROF_MATH, gen_diverse_math(4000));
    bench_corpus("natural_language", NQONLB_PROF_TEXT, gen_diverse_natural_language(4000));
    fuzz_nqonle_containers();
    return 0;
}
