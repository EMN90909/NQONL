#include "../../include/nqonl.h"
#include <cassert>
#include <iostream>
#include <string>
int main() {
    std::string line = "name=demo version=1.0 private=true";
    nqonl_error err{};
    assert(nqonl_validate(reinterpret_cast<const uint8_t*>(line.data()), line.size(), &err) == 0);
    std::string out(256, '\0'); size_t written = 0;
    assert(nqonl_decode_json(reinterpret_cast<const uint8_t*>(line.data()), line.size(),
                             reinterpret_cast<uint8_t*>(out.data()), out.size(), &written, &err) == 0);
    std::cout << "CPP_NQONL_OK\n";
    return 0;
}
