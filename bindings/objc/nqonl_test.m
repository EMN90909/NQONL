#import <stdio.h>
#import "../../include/nqonl.h"
int main(void) {
    const char *s = "name=demo version=1.0 private=true";
    nqonl_error err = {0, 0};
    if (nqonl_validate((const uint8_t *)s, 34, &err) != 0) return 1;
    printf("OBJC_NQONL_OK\n");
    return 0;
}
