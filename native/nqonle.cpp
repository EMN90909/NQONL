// SPDX-License-Identifier: Apache-2.0
// NQONLB / NQONLE Binary Container Engine inside NQNX G1 (Schema ID 0x4E514F45)
#include "nqonl.h"

#include <brotli/decode.h>
#include <brotli/encode.h>
#include <dlfcn.h>
#include <pthread.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {

static inline uint16_t rd16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static inline uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint64_t rd64(const uint8_t *p) {
    uint64_t v = 0; for (int i = 0; i < 8; ++i) v |= (uint64_t)p[i] << (i * 8); return v;
}
static inline void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static inline void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static inline void wr64(uint8_t *p, uint64_t v) { for (int i = 0; i < 8; ++i) p[i] = (uint8_t)(v >> (i * 8)); }

static uint64_t fnv1a_64(const uint8_t *d, size_t n) {
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; ++i) { h ^= d[i]; h *= 1099511628211ULL; }
    return h;
}

static void sha256_bytes(const uint8_t *data, size_t len, uint8_t out[32]) {
    static const uint32_t k[64] = {
        0x428a2f98U,0x71374491U,0xb5c0fbcfU,0xe9b5dba5U,0x3956c25bU,0x59f111f1U,0x923f82a4U,0xab1c5ed5U,
        0xd807aa98U,0x12835b01U,0x243185beU,0x550c7dc3U,0x72be5d74U,0x80deb1feU,0x9bdc06a7U,0xc19bf174U,
        0xe49b69c1U,0xefbe4786U,0x0fc19dc6U,0x240ca1ccU,0x2de92c6fU,0x4a7484aaU,0x5cb0a9dcU,0x76f988daU,
        0x983e5152U,0xa831c66dU,0xb00327c8U,0xbf597fc7U,0xc6e00bf3U,0xd5a79147U,0x06ca6351U,0x14292967U,
        0x27b70a85U,0x2e1b2138U,0x4d2c6dfcU,0x53380d13U,0x650a7354U,0x766a0abbU,0x81c2c92eU,0x92722c85U,
        0xa2bfe8a1U,0xa81a664bU,0xc24b8b70U,0xc76c51a3U,0xd192e819U,0xd6990624U,0xf40e3585U,0x106aa070U,
        0x19a4c116U,0x1e376c08U,0x2748774cU,0x34b0bcb5U,0x391c0cb3U,0x4ed8aa4aU,0x5b9cca4fU,0x682e6ff3U,
        0x748f82eeU,0x78a5636fU,0x84c87814U,0x8cc70208U,0x90befffaU,0xa4506cebU,0xbef9a3f7U,0xc67178f2U
    };
    uint32_t st[8] = {
        0x6a09e667U,0xbb67ae85U,0x3c6ef372U,0xa54ff53aU,
        0x510e527fU,0x9b05688cU,0x1f83d9abU,0x5be0cd19U
    };
    uint8_t buf[64]; size_t bl = 0; uint64_t bitlen = 0;
    #define ROTR(x,n) (((x) >> (n)) | ((x) << (32 - (n))))
    #define XF() do { \
        uint32_t m[64]; \
        for (int _i=0;_i<16;++_i) m[_i]=((uint32_t)buf[_i*4]<<24)|((uint32_t)buf[_i*4+1]<<16)|((uint32_t)buf[_i*4+2]<<8)|buf[_i*4+3]; \
        for (int _i=16;_i<64;++_i){uint32_t s0=ROTR(m[_i-15],7)^ROTR(m[_i-15],18)^(m[_i-15]>>3);uint32_t s1=ROTR(m[_i-2],17)^ROTR(m[_i-2],19)^(m[_i-2]>>10);m[_i]=m[_i-16]+s0+m[_i-7]+s1;} \
        uint32_t a=st[0],b=st[1],c=st[2],d=st[3],e=st[4],f=st[5],g=st[6],h=st[7]; \
        for(int _i=0;_i<64;++_i){uint32_t S1=ROTR(e,6)^ROTR(e,11)^ROTR(e,25),ch=(e&f)^((~e)&g),t1=h+S1+ch+k[_i]+m[_i];uint32_t S0=ROTR(a,2)^ROTR(a,13)^ROTR(a,22),maj=(a&b)^(a&c)^(b&c),t2=S0+maj;h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;} \
        st[0]+=a;st[1]+=b;st[2]+=c;st[3]+=d;st[4]+=e;st[5]+=f;st[6]+=g;st[7]+=h; \
    } while(0)
    for (size_t i=0;i<len;++i){buf[bl++]=data[i];if(bl==64){XF();bitlen+=512;bl=0;}}
    size_t i=bl; if(bl<56){buf[i++]=0x80;while(i<56)buf[i++]=0;}else{buf[i++]=0x80;while(i<64)buf[i++]=0;XF();memset(buf,0,56);}
    bitlen+=(uint64_t)bl*8ULL; for(int j=0;j<8;++j)buf[63-j]=(uint8_t)((bitlen>>(j*8))&0xffU); XF();
    #undef ROTR
    #undef XF
    for (int j=0;j<8;++j){out[j*4]=(uint8_t)(st[j]>>24);out[j*4+1]=(uint8_t)(st[j]>>16);out[j*4+2]=(uint8_t)(st[j]>>8);out[j*4+3]=(uint8_t)(st[j]);}
}

static inline void push_u8(std::vector<uint8_t> &b, uint8_t v) { b.push_back(v); }
static inline void push_uv(std::vector<uint8_t> &b, uint64_t v) {
    while (v >= 0x80ULL) { b.push_back((uint8_t)((v & 0x7FULL) | 0x80ULL)); v >>= 7; }
    b.push_back((uint8_t)v);
}
static inline uint64_t zz_enc(int64_t v) { return ((uint64_t)v << 1) ^ (uint64_t)(v >> 63); }
static inline int64_t zz_dec(uint64_t u) { return (int64_t)((u >> 1) ^ (~(u & 1ULL) + 1ULL)); }
static inline void push_sv(std::vector<uint8_t> &b, int64_t v) { push_uv(b, zz_enc(v)); }
static inline void push_str(std::vector<uint8_t> &b, std::string_view s) {
    push_uv(b, s.size()); b.insert(b.end(), s.begin(), s.end());
}

static int rd_uv(const uint8_t *&p, const uint8_t *end, uint64_t &out) {
    uint64_t v = 0; int shift = 0;
    while (p < end && shift < 64) {
        uint8_t byte = *p++;
        v |= (uint64_t)(byte & 0x7FU) << shift;
        if ((byte & 0x80U) == 0) { out = v; return 0; }
        shift += 7;
    }
    return -1;
}
static inline int rd_sv(const uint8_t *&p, const uint8_t *end, int64_t &out) {
    uint64_t u = 0; if (rd_uv(p, end, u) != 0) return -1; out = zz_dec(u); return 0;
}

/* Optional Zstd via dlopen + Brotli */
typedef size_t (*zstd_comp_fn)(void *, size_t, const void *, size_t, int);
typedef size_t (*zstd_decomp_fn)(void *, size_t, const void *, size_t);
typedef unsigned (*zstd_iserr_fn)(size_t);
static pthread_once_t g_z_once = PTHREAD_ONCE_INIT;
static zstd_comp_fn g_zcomp = nullptr;
static zstd_decomp_fn g_zdecomp = nullptr;
static zstd_iserr_fn g_ziserr = nullptr;
static void load_zstd() {
    void *h = dlopen("libzstd.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!h) return;
    g_zcomp = (zstd_comp_fn)dlsym(h, "ZSTD_compress");
    g_zdecomp = (zstd_decomp_fn)dlsym(h, "ZSTD_decompress");
    g_ziserr = (zstd_iserr_fn)dlsym(h, "ZSTD_isError");
}

static std::vector<uint8_t> compress_stream(const uint8_t *src, size_t n, int quality) {
    pthread_once(&g_z_once, load_zstd);
    std::vector<uint8_t> out;
    if (n == 0) { out.push_back(2); push_uv(out, 0); push_uv(out, 0); return out; }

    size_t bcap = BrotliEncoderMaxCompressedSize(n) + 64;
    if (bcap < n + 128) bcap = n + 128;
    std::vector<uint8_t> bbuf(bcap);
    size_t blen = bcap;
    bool bok = BrotliEncoderCompress(quality, BROTLI_DEFAULT_WINDOW, BROTLI_MODE_TEXT, n, src, &blen, bbuf.data()) != 0;

    std::vector<uint8_t> zbuf;
    size_t zlen = 0; bool zok = false;
    if (g_zcomp && g_ziserr) {
        zbuf.resize(n + (n >> 7) + 128);
        size_t r = g_zcomp(zbuf.data(), zbuf.size(), src, n, quality);
        if (!g_ziserr(r)) { zlen = r; zok = true; }
    }

    if (bok && (!zok || blen <= zlen) && blen <= n) {
        out.push_back(0); push_uv(out, n); push_uv(out, blen);
        out.insert(out.end(), bbuf.begin(), bbuf.begin() + blen);
    } else if (zok && zlen <= n) {
        out.push_back(1); push_uv(out, n); push_uv(out, zlen);
        out.insert(out.end(), zbuf.begin(), zbuf.begin() + zlen);
    } else {
        out.push_back(2); push_uv(out, n); push_uv(out, n);
        out.insert(out.end(), src, src + n);
    }
    return out;
}

static int decompress_stream(const uint8_t *src, size_t src_len, std::vector<uint8_t> &dst) {
    pthread_once(&g_z_once, load_zstd);
    const uint8_t *p = src, *end = src + src_len;
    if (p >= end) return -1;
    uint8_t codec = *p++;
    uint64_t rlen = 0, clen = 0;
    if (rd_uv(p, end, rlen) != 0 || rd_uv(p, end, clen) != 0 || clen > (uint64_t)(end - p)) return -1;
    dst.resize((size_t)rlen);
    if (rlen == 0) return 0;
    if (codec == 0) {
        size_t got = (size_t)rlen;
        if (BrotliDecoderDecompress((size_t)clen, p, &got, dst.data()) != BROTLI_DECODER_RESULT_SUCCESS || got != rlen)
            return -1;
        return 0;
    } else if (codec == 1) {
        if (!g_zdecomp || !g_ziserr) return -1;
        size_t r = g_zdecomp(dst.data(), (size_t)rlen, p, (size_t)clen);
        return (!g_ziserr(r) && r == rlen) ? 0 : -1;
    } else if (codec == 2) {
        memcpy(dst.data(), p, (size_t)rlen);
        return 0;
    }
    return -1;
}

/* Structural Opcodes */
enum : uint8_t {
    OP_NULL        = 0,
    OP_FALSE       = 1,
    OP_TRUE        = 2,
    OP_INT         = 3, /* Reads delta integer from numeric stream */
    OP_RAW_NUM     = 4, /* Numeric lexeme in numeric/content stream */
    OP_DICT_STR    = 5, /* Reads varint val_id from structural stream */
    OP_CONTENT_STR = 6, /* Reads string length + bytes from content stream */
    OP_ARR         = 7, /* uvarint count + elements */
    OP_OBJ_SHAPE   = 8, /* uvarint shape_id + values in shape order */
    OP_OBJ_KEYS    = 9  /* uvarint count + (key_id + value)... */
};

/* Dictionary & Shape Interner */
struct DictTable {
    std::vector<std::string> keys;
    std::unordered_map<std::string, uint32_t> key_map;

    std::vector<std::vector<uint32_t>> shapes;
    std::unordered_map<std::string, uint32_t> shape_map;

    std::vector<std::string> vals;
    std::unordered_map<std::string, uint32_t> val_map;

    uint32_t intern_key(std::string_view k) {
        std::string s(k);
        auto it = key_map.find(s);
        if (it != key_map.end()) return it->second;
        uint32_t id = (uint32_t)keys.size();
        keys.push_back(s);
        key_map.emplace(std::move(s), id);
        return id;
    }

    uint32_t intern_shape(const std::vector<uint32_t> &kvec) {
        std::string key;
        key.resize(kvec.size() * 4);
        memcpy(key.data(), kvec.data(), key.size());
        auto it = shape_map.find(key);
        if (it != shape_map.end()) return it->second;
        uint32_t id = (uint32_t)shapes.size();
        shapes.push_back(kvec);
        shape_map.emplace(std::move(key), id);
        return id;
    }

    uint32_t intern_val(std::string_view v) {
        std::string s(v);
        auto it = val_map.find(s);
        if (it != val_map.end()) return it->second;
        uint32_t id = (uint32_t)vals.size();
        vals.push_back(s);
        val_map.emplace(std::move(s), id);
        return id;
    }

    void seed_profile(nqonlb_profile_t prof) {
        if (prof == NQONLB_PROF_CHAT) {
            for (auto k : {"id","messages","role","content","name","system","tool_calls","model","metadata"}) intern_key(k);
            for (auto v : {"user","assistant","system","tool","function"}) intern_val(v);
            intern_shape({intern_key("id"), intern_key("messages")});
            intern_shape({intern_key("role"), intern_key("content")});
        } else if (prof == NQONLB_PROF_CODE) {
            for (auto k : {"id","path","lang","code","ast","tokens","license","repo"}) intern_key(k);
            for (auto v : {"noqeri","c","cpp","zig","rust","python","go"}) intern_val(v);
        } else if (prof == NQONLB_PROF_MATH) {
            for (auto k : {"id","problem","solution","steps","answer","expr","domain"}) intern_key(k);
            for (auto v : {"algebra","calculus","geometry","logic","number_theory"}) intern_val(v);
        } else if (prof == NQONLB_PROF_TEXT) {
            for (auto k : {"id","title","text","lang","source","tags"}) intern_key(k);
            for (auto v : {"en","fr","es","de","zh","sw","ar"}) intern_val(v);
        } else if (prof == NQONLB_PROF_TRAIN) {
            for (auto k : {"id","tokens","input_ids","labels","attention_mask","loss_mask","weight","sample_id"}) intern_key(k);
            intern_shape({intern_key("id"), intern_key("tokens"), intern_key("labels")});
        }
    }
};

/* Parse NQONL line into streams */
static inline bool is_ws(char c) { return c == ' ' || c == '\t'; }
static inline bool is_letter(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static inline bool is_digit(unsigned char c) { return c >= '0' && c <= '9'; }
static inline bool is_keychar(unsigned char c) { return is_letter(c) || is_digit(c) || c == '-' || c == '.'; }
static inline bool is_atom_ascii(unsigned char c) {
    return c > 32 && c != 127 && c != '=' && c != '{' && c != '}' && c != '[' && c != ']' && c != ',' && c != '"' && c != '\\';
}

static bool is_integer_lexeme(std::string_view s, int64_t &out) {
    if (s.empty() || s.size() > 19) return false;
    size_t i = 0; bool neg = false;
    if (s[0] == '-') { neg = true; i = 1; if (i == s.size()) return false; }
    if (s.size() - i > 1 && s[i] == '0') return false;
    uint64_t acc = 0;
    for (; i < s.size(); ++i) {
        if (!is_digit((unsigned char)s[i])) return false;
        acc = acc * 10ULL + (uint64_t)(s[i] - '0');
        if (acc > (uint64_t)INT64_MAX) return false;
    }
    if (neg && acc == 0) return false;
    out = neg ? -(int64_t)acc : (int64_t)acc;
    return true;
}

static bool is_number_lexeme(std::string_view s) {
    size_t i = 0, n = s.size();
    if (i < n && s[i] == '-') ++i;
    if (i == n || !is_digit((unsigned char)s[i])) return false;
    if (s[i] == '0') ++i; else while (i < n && is_digit((unsigned char)s[i])) ++i;
    if (i < n && s[i] == '.') { ++i; size_t a = i; while (i < n && is_digit((unsigned char)s[i])) ++i; if (i == a) return false; }
    if (i < n && (s[i] == 'e' || s[i] == 'E')) { ++i; if (i < n && (s[i] == '+' || s[i] == '-')) ++i; size_t a = i; while (i < n && is_digit((unsigned char)s[i])) ++i; if (i == a) return false; }
    return i == n;
}

struct NqonlLineEncoder {
    std::string_view s;
    size_t i = 0;
    DictTable &dict;
    std::vector<uint8_t> &st_stream;
    std::vector<uint8_t> &num_stream;
    std::vector<uint8_t> &cnt_stream;
    int64_t prev_int = 0;
    std::unordered_map<std::string, uint32_t> seen_freq;

    void skip() { while (i < s.size() && is_ws(s[i])) ++i; }

    bool parse_quoted(std::string &raw_unescaped, bool &had_escape) {
        if (i >= s.size() || s[i] != '"') return false;
        ++i;
        had_escape = false;
        raw_unescaped.clear();
        while (i < s.size()) {
            unsigned char c = (unsigned char)s[i++];
            if (c == '"') return true;
            if (c < 32) return false;
            if (c == '\\') {
                had_escape = true;
                if (i >= s.size()) return false;
                char e = s[i++];
                switch (e) {
                    case '"': raw_unescaped.push_back('"'); break;
                    case '\\': raw_unescaped.push_back('\\'); break;
                    case '/': raw_unescaped.push_back('/'); break;
                    case 'b': raw_unescaped.push_back('\b'); break;
                    case 'f': raw_unescaped.push_back('\f'); break;
                    case 'n': raw_unescaped.push_back('\n'); break;
                    case 'r': raw_unescaped.push_back('\r'); break;
                    case 't': raw_unescaped.push_back('\t'); break;
                    default: raw_unescaped.push_back('\\'); raw_unescaped.push_back(e); break;
                }
            } else {
                raw_unescaped.push_back((char)c);
            }
        }
        return false;
    }

    bool parse_key(std::string &out) {
        if (i < s.size() && s[i] == '"') {
            bool esc = false;
            return parse_quoted(out, esc);
        }
        if (i >= s.size() || !is_letter((unsigned char)s[i])) return false;
        size_t a = i++;
        while (i < s.size() && is_keychar((unsigned char)s[i])) ++i;
        out.assign(s.substr(a, i - a));
        return true;
    }

    void emit_string_val(std::string_view v) {
        auto it = dict.val_map.find(std::string(v));
        if (it != dict.val_map.end()) {
            push_u8(st_stream, OP_DICT_STR);
            push_uv(st_stream, it->second);
            return;
        }
        if (v.size() <= 48 && dict.vals.size() < 65536) {
            uint32_t &cnt = seen_freq[std::string(v)];
            cnt++;
            if (cnt >= 2) {
                uint32_t id = dict.intern_val(v);
                push_u8(st_stream, OP_DICT_STR);
                push_uv(st_stream, id);
                return;
            }
        }
        push_u8(st_stream, OP_CONTENT_STR);
        push_str(cnt_stream, v);
    }

    bool parse_value(int depth) {
        if (depth > 32 || i >= s.size()) return false;
        char c = s[i];
        if (c == '"') {
            std::string val; bool esc = false;
            if (!parse_quoted(val, esc)) return false;
            emit_string_val(val);
            return true;
        }
        if (c == '{') return parse_object(depth + 1, true);
        if (c == '[') {
            ++i; skip();
            push_u8(st_stream, OP_ARR);
            size_t count_pos = st_stream.size();
            /* Reserve 1 byte placeholder if small, or encode into temp struct chunk */
            std::vector<uint8_t> saved_st;
            saved_st.swap(st_stream);
            uint64_t cnt = 0;
            if (i < s.size() && s[i] == ']') {
                ++i;
            } else {
                for (;;) {
                    if (!parse_value(depth + 1)) { st_stream.swap(saved_st); return false; }
                    ++cnt;
                    bool sep = false; size_t bef = i; skip(); sep = (i > bef);
                    if (i < s.size() && s[i] == ']') { ++i; break; }
                    if (!sep) { st_stream.swap(saved_st); return false; }
                }
            }
            saved_st.swap(st_stream);
            push_uv(st_stream, cnt);
            st_stream.insert(st_stream.end(), saved_st.begin(), saved_st.end());
            (void)count_pos;
            return true;
        }
        size_t a = i;
        while (i < s.size()) {
            unsigned char u = (unsigned char)s[i];
            if (u < 128 && !is_atom_ascii(u)) break;
            if (u <= 32) break;
            ++i;
        }
        if (i == a) return false;
        std::string_view atom = s.substr(a, i - a);
        if (atom == "null") { push_u8(st_stream, OP_NULL); return true; }
        if (atom == "false") { push_u8(st_stream, OP_FALSE); return true; }
        if (atom == "true") { push_u8(st_stream, OP_TRUE); return true; }
        int64_t iv = 0;
        if (is_integer_lexeme(atom, iv)) {
            push_u8(st_stream, OP_INT);
            push_sv(num_stream, iv - prev_int);
            prev_int = iv;
            return true;
        }
        if (is_number_lexeme(atom)) {
            push_u8(st_stream, OP_RAW_NUM);
            push_str(num_stream, atom);
            return true;
        }
        emit_string_val(atom);
        return true;
    }

    bool parse_object(int depth, bool braced) {
        if (depth > 32) return false;
        if (braced) ++i;
        skip();
        if (braced && i < s.size() && s[i] == '}') {
            ++i;
            push_u8(st_stream, OP_OBJ_KEYS);
            push_uv(st_stream, 0);
            return true;
        }
        std::vector<uint32_t> kvec;
        std::vector<uint8_t> val_st;
        std::vector<uint8_t> outer_st;
        outer_st.swap(st_stream);
        for (;;) {
            if (i >= s.size()) { st_stream.swap(outer_st); return false; }
            std::string k;
            if (!parse_key(k)) { st_stream.swap(outer_st); return false; }
            uint32_t kid = dict.intern_key(k);
            kvec.push_back(kid);
            skip();
            if (i >= s.size() || s[i] != '=') { st_stream.swap(outer_st); return false; }
            ++i; skip();
            if (!parse_value(depth + 1)) { st_stream.swap(outer_st); return false; }
            bool sep = false; size_t bef = i; skip(); sep = (i > bef);
            if (braced && i < s.size() && s[i] == '}') { ++i; break; }
            if (!braced && i == s.size()) break;
            if (!sep) { st_stream.swap(outer_st); return false; }
        }
        val_st.swap(st_stream);
        st_stream.swap(outer_st);

        uint32_t sid = dict.intern_shape(kvec);
        push_u8(st_stream, OP_OBJ_SHAPE);
        push_uv(st_stream, sid);
        st_stream.insert(st_stream.end(), val_st.begin(), val_st.end());
        return true;
    }
};

/* Helpers for serializing NQONL or JSONL text on decode */
static bool can_omit_nqonl_quotes(std::string_view v) {
    if (v.empty() || v == "true" || v == "false" || v == "null" || is_number_lexeme(v)) return false;
    for (unsigned char c : v) {
        if (c < 128 && !is_atom_ascii(c)) return false;
        if (c <= 32) return false;
    }
    return true;
}
static bool is_safe_key(std::string_view k) {
    if (k.empty() || !is_letter((unsigned char)k[0])) return false;
    for (char c : k) if (!is_keychar((unsigned char)c)) return false;
    return true;
}
static void emit_json_str(std::string &out, std::string_view s) {
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break; case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break; case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break; case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            default:
                if (c < 32) {
                    static const char hx[] = "0123456789abcdef";
                    out += "\\u00"; out.push_back(hx[c >> 4]); out.push_back(hx[c & 15]);
                } else out.push_back((char)c);
        }
    }
    out.push_back('"');
}

struct StreamDec {
    const DictTable &dict;
    const uint8_t *st, *st_end;
    const uint8_t *nm, *nm_end;
    const uint8_t *cn, *cn_end;
    int64_t prev_int = 0;
    bool as_json = false;

    bool decode_val(int depth, std::string &out) {
        if (st >= st_end || depth > 32) return false;
        uint8_t op = *st++;
        switch (op) {
            case OP_NULL: out += "null"; return true;
            case OP_FALSE: out += "false"; return true;
            case OP_TRUE: out += "true"; return true;
            case OP_INT: {
                int64_t d = 0; if (rd_sv(nm, nm_end, d) != 0) return false;
                prev_int += d;
                out += std::to_string(prev_int);
                return true;
            }
            case OP_RAW_NUM: {
                uint64_t l = 0; if (rd_uv(nm, nm_end, l) != 0 || l > (uint64_t)(nm_end - nm)) return false;
                out.append((const char *)nm, (size_t)l);
                nm += l;
                return true;
            }
            case OP_DICT_STR: {
                uint64_t id = 0; if (rd_uv(st, st_end, id) != 0 || id >= dict.vals.size()) return false;
                std::string_view sv = dict.vals[(size_t)id];
                if (!as_json && can_omit_nqonl_quotes(sv)) out.append(sv);
                else emit_json_str(out, sv);
                return true;
            }
            case OP_CONTENT_STR: {
                uint64_t l = 0; if (rd_uv(cn, cn_end, l) != 0 || l > (uint64_t)(cn_end - cn)) return false;
                std::string_view sv((const char *)cn, (size_t)l);
                cn += l;
                if (!as_json && can_omit_nqonl_quotes(sv)) out.append(sv);
                else emit_json_str(out, sv);
                return true;
            }
            case OP_ARR: {
                uint64_t cnt = 0; if (rd_uv(st, st_end, cnt) != 0) return false;
                out.push_back('[');
                for (uint64_t k = 0; k < cnt; ++k) {
                    if (k) out.push_back(as_json ? ',' : ' ');
                    if (!decode_val(depth + 1, out)) return false;
                }
                out.push_back(']');
                return true;
            }
            case OP_OBJ_SHAPE: {
                uint64_t sid = 0; if (rd_uv(st, st_end, sid) != 0 || sid >= dict.shapes.size()) return false;
                const auto &kvec = dict.shapes[(size_t)sid];
                bool braces = as_json || depth > 0;
                if (braces) out.push_back('{');
                for (size_t k = 0; k < kvec.size(); ++k) {
                    if (k) out.push_back(as_json ? ',' : ' ');
                    std::string_view kn = dict.keys[kvec[k]];
                    if (!as_json && is_safe_key(kn)) out.append(kn);
                    else emit_json_str(out, kn);
                    out.push_back(as_json ? ':' : '=');
                    if (!decode_val(depth + 1, out)) return false;
                }
                if (braces) out.push_back('}');
                return true;
            }
            case OP_OBJ_KEYS: {
                uint64_t cnt = 0; if (rd_uv(st, st_end, cnt) != 0) return false;
                bool braces = as_json || depth > 0 || cnt == 0;
                if (braces) out.push_back('{');
                for (uint64_t k = 0; k < cnt; ++k) {
                    if (k) out.push_back(as_json ? ',' : ' ');
                    uint64_t kid = 0; if (rd_uv(st, st_end, kid) != 0 || kid >= dict.keys.size()) return false;
                    std::string_view kn = dict.keys[(size_t)kid];
                    if (!as_json && is_safe_key(kn)) out.append(kn);
                    else emit_json_str(out, kn);
                    out.push_back(as_json ? ':' : '=');
                    if (!decode_val(depth + 1, out)) return false;
                }
                if (braces) out.push_back('}');
                return true;
            }
        }
        return false;
    }

    /* Fast path extract integer array fields ("tokens" / "input_ids") without building any JSON or NQONL text! */
    bool scan_extract_tokens(uint32_t tok_key_a, uint32_t tok_key_b, std::vector<int64_t> &toks, int depth) {
        if (st >= st_end || depth > 32) return false;
        uint8_t op = *st++;
        switch (op) {
            case OP_NULL: case OP_FALSE: case OP_TRUE: return true;
            case OP_INT: { int64_t d = 0; if (rd_sv(nm, nm_end, d) != 0) return false; prev_int += d; return true; }
            case OP_RAW_NUM: { uint64_t l = 0; if (rd_uv(nm, nm_end, l) != 0 || l > (uint64_t)(nm_end - nm)) return false; nm += l; return true; }
            case OP_DICT_STR: { uint64_t id = 0; return rd_uv(st, st_end, id) == 0 && id < dict.vals.size(); }
            case OP_CONTENT_STR: { uint64_t l = 0; if (rd_uv(cn, cn_end, l) != 0 || l > (uint64_t)(cn_end - cn)) return false; cn += l; return true; }
            case OP_ARR: {
                uint64_t cnt = 0; if (rd_uv(st, st_end, cnt) != 0) return false;
                for (uint64_t k = 0; k < cnt; ++k) if (!scan_extract_tokens(tok_key_a, tok_key_b, toks, depth + 1)) return false;
                return true;
            }
            case OP_OBJ_SHAPE: {
                uint64_t sid = 0; if (rd_uv(st, st_end, sid) != 0 || sid >= dict.shapes.size()) return false;
                const auto &kvec = dict.shapes[(size_t)sid];
                for (uint32_t kid : kvec) {
                    if ((kid == tok_key_a || kid == tok_key_b) && st < st_end && *st == OP_ARR) {
                        st++;
                        uint64_t cnt = 0; if (rd_uv(st, st_end, cnt) != 0) return false;
                        for (uint64_t e = 0; e < cnt; ++e) {
                            if (st < st_end && *st == OP_INT) {
                                st++;
                                int64_t d = 0; if (rd_sv(nm, nm_end, d) != 0) return false;
                                prev_int += d;
                                toks.push_back(prev_int);
                            } else if (!scan_extract_tokens(tok_key_a, tok_key_b, toks, depth + 1)) return false;
                        }
                    } else if (!scan_extract_tokens(tok_key_a, tok_key_b, toks, depth + 1)) return false;
                }
                return true;
            }
            case OP_OBJ_KEYS: {
                uint64_t cnt = 0; if (rd_uv(st, st_end, cnt) != 0) return false;
                for (uint64_t k = 0; k < cnt; ++k) {
                    uint64_t kid = 0; if (rd_uv(st, st_end, kid) != 0) return false;
                    if (!scan_extract_tokens(tok_key_a, tok_key_b, toks, depth + 1)) return false;
                }
                return true;
            }
        }
        return false;
    }
};

struct BlockMeta {
    uint64_t first_rec;
    uint32_t rec_count;
    uint32_t st_off, st_len;
    uint32_t nm_off, nm_len;
    uint32_t cn_off, cn_len;
};

static int parse_container(const uint8_t *buf, size_t len,
                           uint32_t &out_mode, nqonlb_profile_t &out_prof,
                           uint64_t &out_recs, DictTable &dict,
                           std::vector<uint8_t> &raw_st,
                           std::vector<uint8_t> &raw_nm,
                           std::vector<uint8_t> &raw_cn,
                           std::vector<BlockMeta> &blocks,
                           nqonle_stats_t *st_info)
{
    if (!buf || len < 64 || memcmp(buf, "NQNX", 4) != 0 || rd32(buf + 16) != 0x4E514F45U) return -1;
    uint16_t ver = rd16(buf + 4), hsz = rd16(buf + 6);
    uint32_t sec_cnt = rd32(buf + 20);
    uint64_t dir_off = rd64(buf + 24), dir_bytes = rd64(buf + 32);
    uint64_t pay_off = rd64(buf + 40), pay_bytes = rd64(buf + 48);
    uint64_t exp_fnv = rd64(buf + 56);
    if (ver != 1 || hsz != 64 || dir_off != 64 || dir_bytes != (uint64_t)sec_cnt * 32) return -1;
    if (pay_off + pay_bytes > len || fnv1a_64(buf + pay_off, (size_t)pay_bytes) != exp_fnv) return -1;

    const uint8_t *s_hdr=nullptr, *s_sch=nullptr, *s_val=nullptr, *s_st=nullptr, *s_nm=nullptr, *s_cn=nullptr, *s_idx=nullptr, *s_sha=nullptr;
    size_t l_hdr=0, l_sch=0, l_val=0, l_st=0, l_nm=0, l_cn=0, l_idx=0, l_sha=0;
    uint64_t sha_off = 0;

    for (uint32_t i = 0; i < sec_cnt; ++i) {
        const uint8_t *e = buf + dir_off + i * 32;
        uint16_t k = rd16(e); uint64_t off = rd64(e + 8), sz = rd64(e + 16);
        if (off + sz > len) return -1;
        switch (k) {
            case 0x300: s_hdr = buf + off; l_hdr = (size_t)sz; break;
            case 0x301: s_sch = buf + off; l_sch = (size_t)sz; break;
            case 0x302: s_val = buf + off; l_val = (size_t)sz; break;
            case 0x303: s_st  = buf + off; l_st  = (size_t)sz; break;
            case 0x304: s_nm  = buf + off; l_nm  = (size_t)sz; break;
            case 0x305: s_cn  = buf + off; l_cn  = (size_t)sz; break;
            case 0x306: s_idx = buf + off; l_idx = (size_t)sz; break;
            case 0x307: s_sha = buf + off; l_sha = (size_t)sz; sha_off = off; break;
        }
    }
    if (!s_hdr || l_hdr < 20 || !s_sch || !s_idx || !s_sha || l_sha != 32 || sha_off < pay_off) return -1;
    uint8_t digest[32];
    sha256_bytes(buf + pay_off, (size_t)(sha_off - pay_off), digest);
    if (memcmp(digest, s_sha, 32) != 0) return -1;

    if (memcmp(s_hdr, "NQONLE01", 8) != 0 && memcmp(s_hdr, "NQONLB01", 8) != 0) return -1;
    out_prof = (nqonlb_profile_t)s_hdr[8];
    out_mode = (uint32_t)s_hdr[9];
    uint32_t bcnt = rd32(s_hdr + 10);
    out_recs = rd64(s_hdr + 14);

    /* Unpack Schema Dictionary (0x301) */
    std::vector<uint8_t> sch_dec;
    if (decompress_stream(s_sch, l_sch, sch_dec) != 0) return -1;
    {
        const uint8_t *p = sch_dec.data(), *end = p + sch_dec.size();
        uint64_t nk = 0, ns = 0;
        if (rd_uv(p, end, nk) != 0) return -1;
        for (uint64_t i = 0; i < nk; ++i) {
            uint64_t l = 0; if (rd_uv(p, end, l) != 0 || l > (uint64_t)(end - p)) return -1;
            dict.intern_key(std::string_view((const char *)p, (size_t)l)); p += l;
        }
        if (rd_uv(p, end, ns) != 0) return -1;
        for (uint64_t i = 0; i < ns; ++i) {
            uint64_t len_s = 0; if (rd_uv(p, end, len_s) != 0) return -1;
            std::vector<uint32_t> kv((size_t)len_s);
            for (uint64_t j = 0; j < len_s; ++j) {
                uint64_t kid = 0; if (rd_uv(p, end, kid) != 0 || kid >= dict.keys.size()) return -1;
                kv[(size_t)j] = (uint32_t)kid;
            }
            dict.intern_shape(kv);
        }
    }

    /* Unpack Value Dictionary (0x302) */
    std::vector<uint8_t> val_dec;
    if (l_val > 0) {
        if (decompress_stream(s_val, l_val, val_dec) != 0) return -1;
        const uint8_t *p = val_dec.data(), *end = p + val_dec.size();
        uint64_t nv = 0; if (rd_uv(p, end, nv) != 0) return -1;
        for (uint64_t i = 0; i < nv; ++i) {
            uint64_t l = 0; if (rd_uv(p, end, l) != 0 || l > (uint64_t)(end - p)) return -1;
            dict.intern_val(std::string_view((const char *)p, (size_t)l)); p += l;
        }
    }

    if (decompress_stream(s_st, l_st, raw_st) != 0) return -1;
    if (decompress_stream(s_nm, l_nm, raw_nm) != 0) return -1;
    if (decompress_stream(s_cn, l_cn, raw_cn) != 0) return -1;

    /* Index blocks (0x306) */
    const uint8_t *ip = s_idx, *iend = s_idx + l_idx;
    blocks.resize(bcnt);
    for (uint32_t b = 0; b < bcnt; ++b) {
        if ((size_t)(iend - ip) < 36) return -1;
        blocks[b].first_rec = rd64(ip); ip += 8;
        blocks[b].rec_count = rd32(ip); ip += 4;
        blocks[b].st_off = rd32(ip); ip += 4;
        blocks[b].st_len = rd32(ip); ip += 4;
        blocks[b].nm_off = rd32(ip); ip += 4;
        blocks[b].nm_len = rd32(ip); ip += 4;
        blocks[b].cn_off = rd32(ip); ip += 4;
        blocks[b].cn_len = rd32(ip); ip += 4;
        if ((uint64_t)blocks[b].st_off + blocks[b].st_len > raw_st.size() ||
            (uint64_t)blocks[b].nm_off + blocks[b].nm_len > raw_nm.size() ||
            (uint64_t)blocks[b].cn_off + blocks[b].cn_len > raw_cn.size()) return -1;
    }

    if (st_info) {
        memset(st_info, 0, sizeof(*st_info));
        st_info->format_mode = out_mode;
        st_info->profile = (uint32_t)out_prof;
        st_info->container_kind = 256;
        st_info->schema_id = 0x4E514F45U;
        st_info->record_count = out_recs;
        st_info->block_count = bcnt;
        st_info->schema_keys = (uint32_t)dict.keys.size();
        st_info->shape_templates = (uint32_t)dict.shapes.size();
        st_info->value_dict_entries = (uint32_t)dict.vals.size();
        st_info->total_bytes = len;
        st_info->header_bytes = 64 + dir_bytes + l_hdr;
        st_info->schema_dict_bytes = l_sch;
        st_info->value_dict_bytes = l_val;
        st_info->struct_stream_bytes = l_st;
        st_info->numeric_stream_bytes = l_nm;
        st_info->content_stream_bytes = l_cn;
        st_info->index_bytes = l_idx;
        st_info->checksum_bytes = l_sha;
        st_info->compression_effort = (l_hdr >= 22 && s_hdr[21] >= NQONLE_EFFORT_FAST && s_hdr[21] <= NQONLE_EFFORT_EXTREME)
            ? (uint8_t)s_hdr[21] : (uint8_t)NQONLE_EFFORT_BALANCED;
    }
    return 0;
}

} // namespace

static int effort_quality(nqonle_effort_t effort) {
    switch (effort) {
        case NQONLE_EFFORT_FAST: return 1;
        case NQONLE_EFFORT_BALANCED: return 6;
        case NQONLE_EFFORT_HIGH: return 8;
        case NQONLE_EFFORT_ULTRA: return 10;
        case NQONLE_EFFORT_EXTREME: return 11;
        default: return 6;
    }
}

int nqonle_encode_lines_ex(
    const uint8_t *nqonl_bytes,
    size_t nqonl_len,
    nqonlb_profile_t profile,
    int mode,
    size_t block_records,
    nqonle_effort_t effort,
    uint8_t **out_buf,
    size_t *out_len,
    nqonle_stats_t *out_stats)
{
    if ((!nqonl_bytes && nqonl_len > 0) || !out_buf || !out_len) return -1;
    if (block_records == 0) block_records = 4096;
    if (mode != NQONL_BIN_NQONLB && mode != NQONL_BIN_NQONLE) mode = NQONL_BIN_NQONLE;
    if (effort < NQONLE_EFFORT_FAST || effort > NQONLE_EFFORT_EXTREME)
        effort = NQONLE_EFFORT_BALANCED;
    int quality = effort_quality(effort);

    DictTable dict;
    dict.seed_profile(profile);

    std::vector<uint8_t> raw_st, raw_nm, raw_cn;
    std::vector<BlockMeta> blocks;

    /* Split lines & encode in blocks */
    const char *cur = (const char *)nqonl_bytes;
    const char *end = cur + nqonl_len;
    std::vector<std::string_view> lines;
    while (cur < end) {
        const char *nl = (const char *)memchr(cur, '\n', (size_t)(end - cur));
        size_t ll = nl ? (size_t)(nl - cur) : (size_t)(end - cur);
        if (ll > 0 && cur[ll - 1] == '\r') --ll;
        if (ll > 0) lines.emplace_back(cur, ll);
        cur = nl ? (nl + 1) : end;
    }

    uint64_t total_recs = lines.size();
    std::unordered_map<std::string, uint32_t> freq;
    size_t scan_limit = lines.size() < 2048 ? lines.size() : 2048;
    for (size_t li = 0; li < scan_limit; ++li) {
        /* Warm-up frequency map is handled dynamically in NqonlLineEncoder */
        (void)li;
    }

    for (size_t off = 0; off < lines.size(); off += block_records) {
        size_t cnt = (lines.size() - off < block_records) ? (lines.size() - off) : block_records;
        BlockMeta bm{};
        bm.first_rec = (uint64_t)off;
        bm.rec_count = (uint32_t)cnt;
        bm.st_off = (uint32_t)raw_st.size();
        bm.nm_off = (uint32_t)raw_nm.size();
        bm.cn_off = (uint32_t)raw_cn.size();

        int64_t prev_int = 0;
        for (size_t r = 0; r < cnt; ++r) {
            std::string_view ln = lines[off + r];
            NqonlLineEncoder enc{ln, 0, dict, raw_st, raw_nm, raw_cn, prev_int, freq};
            enc.skip();
            bool ok = false;
            if (enc.i < ln.size() && ln[enc.i] == '{') {
                ++enc.i; enc.skip();
                if (enc.i < ln.size() && ln[enc.i] == '}') {
                    ++enc.i; push_u8(raw_st, OP_OBJ_KEYS); push_uv(raw_st, 0); ok = true;
                }
            } else {
                ok = enc.parse_object(0, false);
            }
            enc.skip();
            if (!ok || enc.i != ln.size()) return -1;
            prev_int = enc.prev_int;
        }
        bm.st_len = (uint32_t)(raw_st.size() - bm.st_off);
        bm.nm_len = (uint32_t)(raw_nm.size() - bm.nm_off);
        bm.cn_len = (uint32_t)(raw_cn.size() - bm.cn_off);
        blocks.push_back(bm);
    }

    /* Serialize Schema Dictionary (0x301) & Value Dictionary (0x302) */
    std::vector<uint8_t> raw_sch, raw_val;
    push_uv(raw_sch, dict.keys.size());
    for (const auto &k : dict.keys) push_str(raw_sch, k);
    push_uv(raw_sch, dict.shapes.size());
    for (const auto &kv : dict.shapes) {
        push_uv(raw_sch, kv.size());
        for (uint32_t kid : kv) push_uv(raw_sch, kid);
    }
    push_uv(raw_val, dict.vals.size());
    for (const auto &v : dict.vals) push_str(raw_val, v);

    auto c_sch = compress_stream(raw_sch.data(), raw_sch.size(), quality);
    auto c_val = compress_stream(raw_val.data(), raw_val.size(), quality);
    auto c_st  = compress_stream(raw_st.data(), raw_st.size(), quality);
    auto c_nm  = compress_stream(raw_nm.data(), raw_nm.size(), quality);
    auto c_cn  = compress_stream(raw_cn.data(), raw_cn.size(), quality);

    /* Header (0x300) */
    std::vector<uint8_t> s_hdr(22, 0);
    memcpy(s_hdr.data(), mode == NQONL_BIN_NQONLE ? "NQONLE01" : "NQONLB01", 8);
    s_hdr[8] = (uint8_t)profile;
    s_hdr[9] = (uint8_t)mode;
    s_hdr[21] = (uint8_t)effort; /* reserved header byte; old readers ignore it */
    wr32(s_hdr.data() + 10, (uint32_t)blocks.size());
    wr64(s_hdr.data() + 14, total_recs);

    /* Index (0x306) */
    std::vector<uint8_t> s_idx(blocks.size() * 36);
    for (size_t b = 0; b < blocks.size(); ++b) {
        uint8_t *p = s_idx.data() + b * 36;
        wr64(p + 0,  blocks[b].first_rec);
        wr32(p + 8,  blocks[b].rec_count);
        wr32(p + 12, blocks[b].st_off);
        wr32(p + 16, blocks[b].st_len);
        wr32(p + 20, blocks[b].nm_off);
        wr32(p + 24, blocks[b].nm_len);
        wr32(p + 28, blocks[b].cn_off);
        wr32(p + 32, blocks[b].cn_len);
    }

    /* Assemble NQNX G1 Container (8 sections: 0x300..0x307) */
    const uint32_t sec_cnt = 8;
    const uint64_t dir_off = 64;
    const uint64_t dir_bytes = sec_cnt * 32;
    const uint64_t pay_off = dir_off + dir_bytes; /* 320 */

    struct Sec { uint16_t k; const uint8_t *d; size_t sz; uint64_t off; };
    Sec secs[8] = {
        {0x300, s_hdr.data(), s_hdr.size(), 0},
        {0x301, c_sch.data(), c_sch.size(), 0},
        {0x302, c_val.data(), c_val.size(), 0},
        {0x303, c_st.data(),  c_st.size(),  0},
        {0x304, c_nm.data(),  c_nm.size(),  0},
        {0x305, c_cn.data(),  c_cn.size(),  0},
        {0x306, s_idx.data(), s_idx.size(), 0},
        {0x307, nullptr,      32,           0}
    };
    uint64_t cursor = pay_off;
    for (int i = 0; i < 8; ++i) {
        cursor = (cursor + 7) & ~(uint64_t)7;
        secs[i].off = cursor;
        cursor += secs[i].sz;
    }

    uint8_t *out = (uint8_t *)calloc(1, (size_t)cursor);
    if (!out) return -1;
    memcpy(out, "NQNX", 4);
    wr16(out + 4, 1); wr16(out + 6, 64); wr32(out + 8, 1);
    wr16(out + 12, 256); wr16(out + 14, 1);
    wr32(out + 16, 0x4E514F45U); wr32(out + 20, sec_cnt);
    wr64(out + 24, dir_off); wr64(out + 32, dir_bytes);
    wr64(out + 40, pay_off); wr64(out + 48, cursor - pay_off);

    for (int i = 0; i < 8; ++i) {
        uint8_t *d = out + dir_off + i * 32;
        wr16(d + 0, secs[i].k); wr32(d + 4, 8);
        wr64(d + 8, secs[i].off); wr64(d + 16, secs[i].sz); wr64(d + 24, secs[i].sz);
        if (i < 7 && secs[i].sz) memcpy(out + secs[i].off, secs[i].d, secs[i].sz);
    }
    sha256_bytes(out + pay_off, (size_t)(secs[7].off - pay_off), out + secs[7].off);
    wr64(out + 56, fnv1a_64(out + pay_off, (size_t)(cursor - pay_off)));

    if (out_stats) {
        memset(out_stats, 0, sizeof(*out_stats));
        out_stats->format_mode = (uint32_t)mode;
        out_stats->profile = (uint32_t)profile;
        out_stats->container_kind = 256;
        out_stats->schema_id = 0x4E514F45U;
        out_stats->record_count = total_recs;
        out_stats->block_count = (uint32_t)blocks.size();
        out_stats->schema_keys = (uint32_t)dict.keys.size();
        out_stats->shape_templates = (uint32_t)dict.shapes.size();
        out_stats->value_dict_entries = (uint32_t)dict.vals.size();
        out_stats->total_bytes = cursor;
        out_stats->header_bytes = 64 + dir_bytes + s_hdr.size();
        out_stats->schema_dict_bytes = c_sch.size();
        out_stats->value_dict_bytes = c_val.size();
        out_stats->struct_stream_bytes = c_st.size();
        out_stats->numeric_stream_bytes = c_nm.size();
        out_stats->content_stream_bytes = c_cn.size();
        out_stats->index_bytes = s_idx.size();
        out_stats->checksum_bytes = 32;
        out_stats->compression_effort = (uint8_t)effort;
    }

    *out_buf = out;
    *out_len = (size_t)cursor;
    return 0;
}

int nqonle_encode_lines(
    const uint8_t *nqonl_bytes,
    size_t nqonl_len,
    nqonlb_profile_t profile,
    int mode,
    size_t block_records,
    uint8_t **out_buf,
    size_t *out_len,
    nqonle_stats_t *out_stats)
{
    return nqonle_encode_lines_ex(nqonl_bytes, nqonl_len, profile, mode,
                                  block_records, NQONLE_EFFORT_BALANCED,
                                  out_buf, out_len, out_stats);
}

int nqonle_decode_range(
    const uint8_t *buf,
    size_t len,
    size_t start_rec,
    size_t max_recs,
    int as_json,
    uint8_t **out_text,
    size_t *out_len)
{
    if (!buf || !out_text || !out_len) return -1;
    uint32_t mode = 0; nqonlb_profile_t prof = NQONLB_PROF_GENERAL;
    uint64_t total_recs = 0;
    DictTable dict;
    std::vector<uint8_t> raw_st, raw_nm, raw_cn;
    std::vector<BlockMeta> blocks;
    if (parse_container(buf, len, mode, prof, total_recs, dict, raw_st, raw_nm, raw_cn, blocks, nullptr) != 0) return -1;

    std::string out;
    out.reserve(raw_st.size() * 2 + raw_cn.size() + 64);
    size_t end_rec = (max_recs == 0 || start_rec + max_recs < start_rec) ? (size_t)total_recs : (start_rec + max_recs);
    if (end_rec > total_recs) end_rec = (size_t)total_recs;

    for (const auto &bm : blocks) {
        if (bm.first_rec + bm.rec_count <= start_rec) continue;
        if (bm.first_rec >= end_rec) break;
        StreamDec dec{
            dict,
            raw_st.data() + bm.st_off, raw_st.data() + bm.st_off + bm.st_len,
            raw_nm.data() + bm.nm_off, raw_nm.data() + bm.nm_off + bm.nm_len,
            raw_cn.data() + bm.cn_off, raw_cn.data() + bm.cn_off + bm.cn_len,
            0, as_json != 0
        };
        for (uint32_t r = 0; r < bm.rec_count; ++r) {
            size_t gi = (size_t)bm.first_rec + r;
            if (gi >= end_rec) break;
            std::string rec;
            if (!dec.decode_val(0, rec)) return -1;
            if (gi >= start_rec) {
                out += rec;
                out.push_back('\n');
            }
        }
    }

    uint8_t *res = (uint8_t *)malloc(out.size() + 1);
    if (out.size()) memcpy(res, out.data(), out.size());
    res[out.size()] = '\0';
    *out_text = res;
    *out_len = out.size();
    return 0;
}

int nqonle_decode_lines(
    const uint8_t *buf,
    size_t len,
    int as_json,
    uint8_t **out_text,
    size_t *out_len)
{
    return nqonle_decode_range(buf, len, 0, 0, as_json, out_text, out_len);
}

int nqonle_extract_tokens_i64(
    const uint8_t *buf,
    size_t len,
    int64_t *out_tokens,
    size_t max_tokens,
    size_t *out_token_count,
    uint64_t *out_sample_offsets,
    size_t max_samples,
    size_t *out_sample_count)
{
    if (!buf || !out_token_count) return -1;
    uint32_t mode = 0; nqonlb_profile_t prof = NQONLB_PROF_GENERAL;
    uint64_t total_recs = 0;
    DictTable dict;
    std::vector<uint8_t> raw_st, raw_nm, raw_cn;
    std::vector<BlockMeta> blocks;
    if (parse_container(buf, len, mode, prof, total_recs, dict, raw_st, raw_nm, raw_cn, blocks, nullptr) != 0) return -1;

    uint32_t ka = UINT32_MAX, kb = UINT32_MAX;
    if (dict.key_map.count("tokens")) ka = dict.key_map["tokens"];
    if (dict.key_map.count("input_ids")) kb = dict.key_map["input_ids"];

    std::vector<int64_t> all_toks;
    size_t sc = 0;
    for (const auto &bm : blocks) {
        StreamDec dec{
            dict,
            raw_st.data() + bm.st_off, raw_st.data() + bm.st_off + bm.st_len,
            raw_nm.data() + bm.nm_off, raw_nm.data() + bm.nm_off + bm.nm_len,
            raw_cn.data() + bm.cn_off, raw_cn.data() + bm.cn_off + bm.cn_len,
            0, false
        };
        for (uint32_t r = 0; r < bm.rec_count; ++r) {
            if (out_sample_offsets && sc < max_samples) out_sample_offsets[sc] = (uint64_t)all_toks.size();
            ++sc;
            if (!dec.scan_extract_tokens(ka, kb, all_toks, 0)) return -1;
        }
    }
    *out_token_count = all_toks.size();
    if (out_sample_count) *out_sample_count = sc;
    if (all_toks.size() > max_tokens) return -2;
    if (out_tokens && !all_toks.empty()) memcpy(out_tokens, all_toks.data(), all_toks.size() * sizeof(int64_t));
    return 0;
}

int nqonle_inspect(const uint8_t *buf, size_t len, nqonle_stats_t *out_stats) {
    if (!buf || !out_stats) return -1;
    uint32_t mode = 0; nqonlb_profile_t prof = NQONLB_PROF_GENERAL; uint64_t total_recs = 0;
    DictTable dict; std::vector<uint8_t> st, nm, cn; std::vector<BlockMeta> blocks;
    return parse_container(buf, len, mode, prof, total_recs, dict, st, nm, cn, blocks, out_stats);
}

void nqonle_free(void *ptr) { free(ptr); }
