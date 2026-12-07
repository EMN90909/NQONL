#include "../../include/nqonl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    const char *line = "name=demo version=1.0 private=true";
    nqonl_error err = {0, 0};
    assert(nqonl_abi_version() == 1);
    assert(nqonl_validate((const uint8_t *)line, strlen(line), &err) == 0);
    uint8_t json[256]; size_t written = 0;
    assert(nqonl_decode_json((const uint8_t *)line, strlen(line), json, sizeof(json), &written, &err) == 0);
    assert(written > 0);
    printf("C11_NQONL_OK\n");
    return 0;
}
