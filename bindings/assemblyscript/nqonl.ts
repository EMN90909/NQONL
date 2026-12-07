export function nqonl_validate_wasm(ptr: usize, len: i32): i32 {
  let i: i32 = 0, pairs = 0;
  while (i < len) {
    while (i < len && (load<u8>(ptr + <usize>i) == 32 || load<u8>(ptr + <usize>i) == 10)) i++;
    if (i >= len) break;
    const ks = i;
    while (i < len && load<u8>(ptr + <usize>i) != 61 && load<u8>(ptr + <usize>i) != 32) i++;
    if (i == ks || i >= len || load<u8>(ptr + <usize>i) != 61) return -2;
    i++;
    if (i >= len || load<u8>(ptr + <usize>i) == 32) return -3;
    while (i < len && load<u8>(ptr + <usize>i) != 32 && load<u8>(ptr + <usize>i) != 10) i++;
    pairs++;
  }
  return pairs > 0 ? 0 : -1;
}
