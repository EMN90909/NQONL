#include <stddef.h>
#include <stdint.h>
int nqonl_wasm_abi(void) { return 1; }
int nqonl_wasm_validate(const uint8_t *s, size_t len) {
    if (!s || len == 0) return -1;
    size_t i = 0;
    int pairs = 0;
    while (i < len) {
        while (i < len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) i++;
        if (i >= len) break;
        size_t ks = i;
        while (i < len && s[i] != '=' && s[i] != ' ' && s[i] != '\n') i++;
        if (i == ks || i >= len || s[i] != '=') return -2;
        i++; /* '=' */
        if (i >= len || s[i] == ' ' || s[i] == '\n') return -3;
        if (s[i] == '"') {
            i++;
            while (i < len && s[i] != '"') { if (s[i] == '\\') i++; i++; }
            if (i >= len || s[i] != '"') return -4;
            i++;
        } else {
            while (i < len && s[i] != ' ' && s[i] != '\t' && s[i] != '\n' && s[i] != '\r') i++;
        }
        pairs++;
    }
    return pairs > 0 ? 0 : -1;
}
