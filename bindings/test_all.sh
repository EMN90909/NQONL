#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

export LD_LIBRARY_PATH="$ROOT/build:${LD_LIBRARY_PATH:-}"
export PYTHONPATH="$ROOT/src:$ROOT/bindings/python:${PYTHONPATH:-}"

cc -std=c11 -O2 -Iinclude bindings/c/test_nqonl.c build/libnqonl.so -Wl,-rpath,"$ROOT/build" -o /tmp/nqonl_c_test && /tmp/nqonl_c_test
c++ -std=c++17 -O2 -Iinclude bindings/cpp/test_nqonl.cpp build/libnqonl.so -Wl,-rpath,"$ROOT/build" -o /tmp/nqonl_cpp_test && /tmp/nqonl_cpp_test
(cd bindings/rust && cargo test --quiet) && echo "RUST_NQONL_OK"
(cd bindings/go && go test ./...) && echo "GO_NQONL_OK"
(cd bindings/java && javac Nqonl.java && java Nqonl && rm -f *.class)
kotlinc bindings/kotlin/Nqonl.kt -include-runtime -d /tmp/nqonl_kt.jar && java -jar /tmp/nqonl_kt.jar
(cd bindings/csharp && dotnet run --nologo)
(cd bindings/fsharp && dotnet run --nologo)
(cd bindings/vbnet && dotnet run --nologo)
php bindings/php/test_nqonl.php
ruby bindings/ruby/test_nqonl.rb
perl bindings/perl/test_nqonl.pl
python3 -c "import sys; sys.path.insert(0, 'bindings/python'); import nqonl; assert nqonl.parse_record('name=demo version=1.0') == {'name': 'demo', 'version': '1.0'}; print('PYTHON_NQONL_OK')"
node --test bindings/javascript/index.test.mjs && echo "JS_NQONL_OK"
(cd bindings/typescript && tsc && node dist/test_nqonl.js && rm -rf dist)
asc bindings/assemblyscript/nqonl.ts -O3 --outFile /tmp/as_nqonl.wasm
node -e "import { loadNqonlWasm } from './bindings/wasm/nqonl_wasm.mjs'; const w = await loadNqonlWasm('/tmp/as_nqonl.wasm'); if (!w.validate('name=demo version=1.0 private=true')) process.exit(1); console.log('AS_WASM_NQONL_OK')"
clang --target=wasm32 -O3 -nostdlib -Wl,--no-entry -Wl,--export=nqonl_wasm_validate -Wl,--export=__heap_base -Wl,--import-memory bindings/c/nqonl_wasm.c -o /tmp/c_nqonl.wasm
node -e "import { loadNqonlWasm } from './bindings/wasm/nqonl_wasm.mjs'; const w = await loadNqonlWasm('/tmp/c_nqonl.wasm'); if (!w.validate('name=demo version=1.0 private=true')) process.exit(1); console.log('WASM_NQONL_OK')"
dart run bindings/dart/test/nqonl_test.dart
lua5.4 bindings/lua/test_nqonl.lua
bash bindings/bash/test_nqonl.sh
solcjs --bin --abi bindings/solidity/NqonlValidator.sol -o /tmp/sol_nqonl >/dev/null && echo "SOLIDITY_NQONL_OK"
groovy bindings/groovy/Nqonl.groovy
clojure bindings/clojure/nqonl.clj
mkdir -p /tmp/hs_nqonl && ghc -O2 -outputdir /tmp/hs_nqonl bindings/haskell/Nqonl.hs -o /tmp/nqonl_hs && /tmp/nqonl_hs
ocamlc bindings/ocaml/nqonl.ml -o /tmp/nqonl_ml && /tmp/nqonl_ml
erlc -o /tmp bindings/erlang/nqonl.erl && erl -pa /tmp -noshell -s nqonl main
elixir bindings/elixir/nqonl.exs
Rscript bindings/r/nqonl.R
gfortran -O2 bindings/fortran/nqonl.f90 build/libnqonl.so -Wl,-rpath,"$ROOT/build" -o /tmp/nqonl_f90 && /tmp/nqonl_f90
cc -std=c11 -O2 -c bindings/c/nqonl_wasm.c -o /tmp/nqonl_wasm.o
cobc -x -O2 bindings/cobol/nqonl.cob /tmp/nqonl_wasm.o -o /tmp/nqonl_cob && /tmp/nqonl_cob
gcc -O2 bindings/objc/nqonl_test.m build/libnqonl.so -Wl,-rpath,"$ROOT/build" -o /tmp/nqonl_objc && /tmp/nqonl_objc
mkdir -p /tmp/scala_nqonl && scalac -d /tmp/scala_nqonl bindings/scala/Nqonl.scala && scala -cp /tmp/scala_nqonl nqonl.Nqonl
ZIG_BIN="${ZIG_BIN:-$(command -v zig || echo /tmp/toolchains/zig-linux-x86_64-0.13.0/zig)}"
"$ZIG_BIN" run bindings/zig/test_nqonl.zig -lc -Iinclude build/libnqonl.so -rpath "$ROOT/build"
SWIFTC_BIN="${SWIFTC_BIN:-$(command -v swiftc || echo /tmp/toolchains/swift-6.0.3-RELEASE-ubuntu24.04/usr/bin/swiftc)}"
"$SWIFTC_BIN" bindings/swift/Nqonl.swift bindings/swift/main.swift -o /tmp/nqonl_swift && /tmp/nqonl_swift
JULIA_BIN="${JULIA_BIN:-$(command -v julia || echo /tmp/toolchains/julia-1.11.3/bin/julia)}"
"$JULIA_BIN" bindings/julia/test_nqonl.jl
PWSH_BIN="${PWSH_BIN:-$(command -v pwsh || echo /tmp/toolchains/pwsh/pwsh)}"
"$PWSH_BIN" -NoProfile -File bindings/powershell/test_nqonl.ps1

echo "=== All 36 NQONL language bindings passed! ==="
