# NQONL — Noqeri Object Notation Lines

Apache-2.0 licensed strict object-only 0.1 grammar, with a pure Noqeri core and a separate optimized C++ backend. This is experimental source, not a qualified release.

```nqonl
id=1 name=Noqeri active=true tags=[ai native]
id=2 name="Noqeri AI" active=true
```

Import `src/nqonl.noqeri` with the Noqeri compiler. `nqonl_validate_record(bytes)` returns 0 or a negative status; `nqonl_to_json(bytes, destination)` returns bytes written or a negative status. The conversion preserves number lexemes, including large integers, without floating-point conversion. A negative result invalidates any partially written destination. Caller must supply disjoint source and destination buffers. `nqonl_from_json(bytes, destination)` encodes a JSON object as compact NQONL with decoded Unicode, safe quote omission and exact number lexemes. `nqonl_write_json_line` adds LF. `nqonl_stream_byte(buffer, used, byte, next)` assembles bounded records across arbitrary chunks with CRLF support; the caller validates each completed record and controls I/O/backpressure. At EOF, validate the remaining nonempty bytes as one record without stripping CR. `nqonl_line_end` locates LF in a buffered chunk. Limits: 1 MiB record, depth 32, 1024 simultaneously active keys, 4096-byte primitive numeric lexemes. Duplicate decoded keys are rejected. No executable input. See SPEC.md for the target grammar. C11 AOT qualification passed at -O0 and -O3 with the alias-safe compiler patch in Noqeri PR #160. File/iterator APIs and portable schema, diagnostics, indexes, compression, CLI and language adapters are described below. NQNX strict training integration is opt-in. Legacy JavaScript Noqeri dialect is intentionally unchanged.

Run `noqeri check tests/nqonl_native.noqeri` and `noqeri run tests/nqonl_native.noqeri -O0`; expected printed output: 0. CI builds the compiler from the pinned Noqeri revision. No local compiler qualification is claimed.

## Legacy portable tooling (experimental)
Install locally with `python -m pip install .` or set `PYTHONPATH=bindings/python` and run `python -m nqonl_cli`. This portable CLI uses the Python binding, not the native compiler; the Noqeri-generated native CLI is now available separately. Noqeri file APIs are in src/nqonl_file.noqeri, with caller-owned buffers and pull backpressure.
```sh
nqonl validate data.nqonl --schema schema.json
nqonl convert data.jsonl data.nqonl.gz --from jsonl --to nqonl
nqonl convert data.nqonl - --from nqonl --to jsonl
nqonl index data.nqonl data.idx
nqonl verify-index data.nqonl data.idx
nqonl get data.nqonl data.idx 0
nqonl benchmark data.nqonl
```
Gzip is streamed with an 8 GiB decoded NQONL budget. Index format v1 stores byte offsets, record lengths, SHA-256 per record and full-source digest; verification scans source, so verified lookup is O(file size), not O(1). This is corruption detection, not authentication. CSV/TSV and the space-delimited NQSV subset preserve strings; optional --infer-types changes types explicitly and --inherit expands trailing missing NQSV columns. Table export requires --columns and rejects nonstrings/missing fields. Schema supports a documented subset only (type, required, properties, additionalProperties, items). JS, Go and Rust adapters spawn the Python CLI and stream exact JSON text, not native FFI. Benchmark results compare portable Python implementations only, not native Noqeri speed; CI smoke results are not representative.

Use `--nqsv-profile scalar` for quote-sensitive NQSV scalar import/export (JSON escapes, exact numeric lexemes, booleans/null, no nesting); `--inherit` expands trailing cells explicitly. Default `native` is the string-only doubled-quote profile, not the full extended binary NQSV format. Schema errors report record-start byte offsets; syntax diagnostics report parser byte offsets.

Run `PYTHONPATH=bindings/python python benchmarks/compare.py --records 10000 --repeats 5` for the seeded synthetic comparison: exact logical record digest verification, raw/gzip size, parse/write medians, Python allocation peaks. Not a native Noqeri benchmark or representative of all datasets.

## Compiled CLI and C ABI (experimental)

The default lightweight C++ core has no third-party parsing dependencies. The Noqeri-generated alternative compiles the pure-Noqeri parser to C11 and uses the same public ABI v1 and compiled C++ host for files, threads and optional codecs. Neither compiled CLI needs Python or Node.js at runtime. The full CLI build uses libzstd, simdjson (extended NQSV/schema) and OpenSSL (SHA-256). On Linux:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
# Or build using the qualified Noqeri compiler revision 33e0fb0:
bash scripts/build-noqeri.sh /path/to/noqeri "$PWD/build-noqeri"
```

The C++ CLI is build/nqonl-native; the generated Noqeri CLI is build-noqeri/nqonl. Both use a shared host CLI; it is not an entirely pure-Noqeri application. Native tools write to stdout; redirect to a new file, not the input file. Examples (use the appropriate binary path):

```sh
nqonl validate data.nqonl --workers 4
nqonl to-jsonl data.nqonl --workers 4 > data.jsonl
nqonl from-jsonl data.jsonl --zstd > data.nqonl.zst
nqonl to-jsonl data.nqonl.zst > restored.jsonl
nqonl nqsv-to-jsonl table.nqsv > table.jsonl
nqonl nqsvb-to-jsonl table.nqsvb > table.jsonl
nqonl nqsv-from-nqonl table.nqonl --schema columns.json > table.nqsv
nqonl nqsvb-from-nqonl table.nqonl --schema columns.json > table.nqsvb
nqonl validate data.nqonl --schema schema.json
nqonl csv-from data.csv > data.nqonl
nqonl csv-to data.nqonl --schema column-names.json > data.csv
nqonl index data.nqonl > data.idx
nqonl verify-index data.nqonl data.idx
nqonl get data.nqonl data.idx 0
```

Extended NQSV readers support schema, nullable fields, inheritance, defaults, dictionaries, integer deltas and block resets; packed NQSVB001 readers support all specified scalar types. The writer uses an explicit schema array of name/type/nullable objects, inheritance, integer deltas and block resets; automatic dictionary/default selection is not implemented. NQSV is capped to 1024 columns for NQONL compatibility; packed decoded cell and byte budgets are enforced. NQSV is sequential; NQONL parallel decoding uses bounded ordered batches. Native schema supports only type (single type string), required, properties, additionalProperties and items; the simdjson schema engine may reject exact number lexemes outside its representable range. CSV/TSV imports and exports preserve string cells; explicit columns are a JSON array. Indexes require uncompressed input, verify the whole source and detect accidental corruption, not adversarial tampering. The native commands and reverse NQSV encoders have dedicated CI tests; see current run status before using in production. Zstandard decoding caps window memory at 8 MiB. Public ABI consumer tests do not check out the private NQNX repository; NQNX runs its own integration tests.

Direct C/C++ callers include include/nqonl.h, link libnqonl, and use caller-owned disjoint buffers. The C ABI is shared across both backends; the Noqeri-generated adapter reports record-start diagnostic offsets until the Noqeri parser supplies exact error positions. The C++ backend reports parser-relative offsets. NQNX's native dataset profile accepts the explicit library path, with no subprocess.

### Native benchmark evidence (not release claims)

On the 1,000,000-row ASCII fixture, run 47656017692 recorded 15.2841M records/s for C++ NQONL validation versus 11.4693M records/s for simdjson DOM parsing; JSON projection was 5.49916M records/s. Validation and DOM materialization are different operations. The raw input sizes were 81,888,890 versus 97,888,890 bytes. Results depend on hardware, schema and data. The same workflow completed 100,000 libFuzzer iterations with ASan/UBSan. The Noqeri-generated benchmark is separately gated; no claim of pure-Noqeri superiority is made.

Known gaps: complete native feature/option parity with the Python CLI (including gzip and automatic metadata selection), full NQNX training qualification, larger representative benchmark suites, cross-platform release artifacts and package publication.
## Adaptive lossless effort profiles

`nqonle_encode_lines_ex` supports `FAST`, `BALANCED`, `HIGH`, `ULTRA`, and
`EXTREME` search profiles (2x, 4x, 8x, 12x, and 20x requested targets).
Compression remains lossless and chooses the smallest valid stream; no profile
silently removes records or expands incompressible input. The selected profile
is stored in the NQONLE header and reported by `nqonle_inspect`. The original
`nqonle_encode_lines` API remains a balanced-compatible wrapper.
