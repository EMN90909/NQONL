# NQONL — Noqeri Object Notation Lines

Apache-2.0 licensed, pure Noqeri implementation of the strict object-only 0.1 grammar. This is experimental source, not a qualified release.

```nqonl
id=1 name=Noqeri active=true tags=[ai native]
id=2 name="Noqeri AI" active=true
```

Import `src/nqonl.noqeri` with the Noqeri compiler. `nqonl_validate_record(bytes)` returns 0 or a negative status; `nqonl_to_json(bytes, destination)` returns bytes written or a negative status. The conversion preserves number lexemes, including large integers, without floating-point conversion. A negative result invalidates any partially written destination. Caller must supply disjoint source and destination buffers. `nqonl_from_json(bytes, destination)` encodes a JSON object as compact NQONL with decoded Unicode, safe quote omission and exact number lexemes. `nqonl_write_json_line` adds LF. `nqonl_stream_byte(buffer, used, byte, next)` assembles bounded records across arbitrary chunks with CRLF support; the caller validates each completed record and controls I/O/backpressure. At EOF, validate the remaining nonempty bytes as one record without stripping CR. `nqonl_line_end` locates LF in a buffered chunk. Limits: 1 MiB record, depth 32, 1024 simultaneously active keys, 4096-byte primitive numeric lexemes. Duplicate decoded keys are rejected. No executable input. See SPEC.md for the target grammar. Native AOT qualification is failing, although interpreter tests pass. File/iterator APIs and portable schema, diagnostics, indexes, compression, CLI and language adapters are described below. NQNX strict training integration is opt-in. Legacy JavaScript Noqeri dialect is intentionally unchanged.

Run `noqeri check tests/nqonl_native.noqeri` and `noqeri run tests/nqonl_native.noqeri -O0`; expected printed output: 0. CI builds the compiler from the pinned Noqeri revision. No local compiler qualification is claimed.

## Tooling (experimental)
Install locally with `python -m pip install .` or set `PYTHONPATH=bindings/python` and run `python -m nqonl_cli`. This portable CLI uses the Python binding, not the native compiler; native AOT parity is currently failing. Noqeri file APIs are in src/nqonl_file.noqeri, with caller-owned buffers and pull backpressure.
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
