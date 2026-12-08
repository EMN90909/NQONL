# NQONL — Noqeri Object Notation Lines

**Version:** 0.1 draft  
**Status:** Draft specification with experimental native implementation  
**Repository:** https://github.com/EMN90909/NQONL  
**Extension:** `.nqonl`  
**Specification license:** Apache-2.0  
**Implementation license:** Apache-2.0

## 1. Purpose

NQONL is a compact, UTF-8, line-oriented structured data format intended for AI datasets, event streams, application records and data exchange. Each physical line contains one independent record. It removes unnecessary outer braces, commas and quotation marks while preserving unambiguous, lossless representation of supported values.

```nqonl
id=1 name=Noqeri active=true tags=[ai native]
id=2 name="Noqeri AI" active=true
id=3 value="true" enabled=true
```

NQONL is a data format, not executable Noqeri code. Any language may implement it without installing Noqeri. The standalone repository owns the specification, reference implementation and conformance tests. Noqeri and NQNX consume versioned releases rather than maintaining divergent parsers.

## 2. Design goals and non-goals

- Minimal syntax, deterministic interpretation, readable UTF-8 and independent records.
- Streaming, bounded memory, optional schema validation and parallel decoding.
- Lossless conversion of the supported JSON object data model.
- Native Noqeri implementation when compiler capabilities permit; portable bindings for other languages.
- No mandatory headers, indexes, compression, runtime or network services.
- No implicit cross-record inheritance in core NQONL; use NQSV for tabular inheritance.
- No promise of smaller compressed files, fewer model tokens or faster parsing without benchmarks.

## 3. Core syntax

| Syntax | Meaning |
|---|---|
| `key=value` | Field assignment |
| Space or tab | Separates fields or array elements |
| LF or CRLF | Record boundary |
| `true`, `false` | Boolean |
| `null` | Null |
| `42`, `-3.5`, `1e6` | Number |
| `Noqeri` | Unquoted string |
| `"New York"` | Quoted string |
| `""` | Empty string |
| `[ai native]` | Array |
| `{city=Nairobi country=Kenya}` | Nested object |

Outer record braces are omitted. Nested objects retain braces to establish boundaries. Arrays use brackets and whitespace, not commas. Optional quotation means quotes may be omitted only when the resulting value has the intended type and contains no reserved characters. Quotes are required for ambiguous strings such as `"true"`, `"123"`, `"null"`, multiword strings and strings containing structural characters.

```nqonl
id=1 profile={name=James location={city=Nairobi country=Kenya}} tags=[ai native] scores=[98 95 87]
"full name"="Mary Jane" active=false notes="line one\nline two"
```

### 3.1 Proposed grammar (EBNF)

```ebnf
record = ws, [field, {sep, field}], ws ;
field  = key, ws, "=", ws, value ;
key    = identifier | quoted ;
value  = quoted | atom | array | object ;
array  = "[", ws, [value, {sep, value}], ws, "]" ;
object = "{", ws, [field, {sep, field}], ws, "}" ;
ws     = {" " | TAB} ;
sep    = (" " | TAB), ws ;
```

`identifier` is an ASCII letter or underscore followed by ASCII letters, digits, underscores, hyphens or dots. Other keys use quoted strings. `atom` is a nonempty run of Unicode scalar values excluding whitespace, controls, `=`, braces, brackets, comma, quote and backslash. `quoted` follows JSON string escaping, including `\"`, `\\`, `\n`, `\t`, `\r`, `\b`, `\f` and `\uXXXX`; reject invalid surrogate sequences. Literal newlines inside strings are forbidden. Unicode text is preserved without automatic normalization.

Classify atoms in this order: exact lowercase boolean/null literals, JSON number grammar, otherwise string. Numeric-looking atoms that do not match JSON number grammar (such as `01`) are strings. Nonfinite numbers are not numeric values. Preserve number lexemes or arbitrary precision in lossless mode; report overflow rather than silently rounding in typed mode.

### 3.2 Record rules

- UTF-8 without BOM for canonical output; strict readers reject invalid UTF-8 and BOM.
- One object per physical line; blank lines are invalid in strict mode. A final newline is recommended but not required.
- An empty object is represented by a dedicated `{} ` record (without the trailing space in canonical output). This is the sole top-level brace exception; grammar above is supplemented by this special case. Empty files contain zero records.
- Reject duplicate keys at every nesting level, missing values, unexpected delimiters and trailing junk.
- Field order has no semantic significance; preserve insertion order by default for reproducible conversion.
- Missing fields differ from explicit null. Records do not inherit previous values.
- Comments, multiline records and directives are not core syntax. Optional extensions require explicit configuration and must not silently change core semantics.

## 4. Canonical writing and configuration

Canonical writer: single ASCII space between fields/elements, no spaces around `=`, LF endings, shortest safe string representation, quoted keys when necessary, and JSON-compatible number spelling. Preserve input numeric precision; do not promise a unique byte representation for mathematically equivalent numbers. Emit a final LF for each record. Empty arrays and nested objects are `[]` and `{}`.

Optional configuration is supplied through API options or a separate configuration file, not mandatory dataset headers. Suggested options: strict mode, schema, maximum record bytes, maximum nesting depth, maximum fields, error policy, compression and indexing. A permissive reader may skip blank lines only when explicitly requested. It must never silently reinterpret ambiguous values.

## 5. Relationship to Noqeri formats

| Format | Data model | Best use |
|---|---|---|
| NQON | Proposed structured document | Nested objects and whole documents |
| NQONL | Independent object per line | LLM datasets, events, streaming |
| NQSV | Tabular rows with optional typing/inheritance | Repeated structured columns |

Example equivalent data:

```jsonl
{"id":1,"name":"James","active":true,"country":"Kenya"}
{"id":2,"name":"John","active":true,"country":"Kenya"}
```

```nqonl
id=1 name=James active=true country=Kenya
id=2 name=John active=true country=Kenya
```

```nqsv
id name active country
1 James 1 Kenya
2 John 1
```

The NQSV example requires an agreed boolean schema and inheritance enabled. Conversion expands inherited values before producing NQONL. NQONL-to-NQSV requires a fixed column schema and explicit handling of missing versus null values. Nested values require an agreed encoding or rejection; never silently flatten or discard information. NQON document conversion depends on its separately versioned grammar; a document array of objects maps naturally to NQONL records.

## 6. Standalone repository layout

```text
NQONL/
├── README.md
├── SPEC.md
├── LICENSE
├── CHANGELOG.md
├── src/
│   ├── lexer/
│   ├── parser/
│   ├── encoder/
│   ├── decoder/
│   ├── schema/
│   ├── streaming/
│   ├── indexing/
│   └── integrity/
├── bindings/
│   ├── noqeri/
│   ├── python/
│   ├── rust/
│   ├── c/
│   ├── javascript/
│   └── go/
├── tools/
│   ├── converter/
│   └── validator/
├── tests/
│   ├── conformance/
│   ├── invalid/
│   ├── roundtrip/
│   └── fuzz/
├── benchmarks/
├── examples/
└── .github/workflows/ci.yml
```

Use actual source extensions supported by the chosen compiler. Directory names are proposed, not existing modules. Keep a single authoritative reference parser; bindings may wrap it or implement the grammar independently and pass the same conformance suite.

## 7. Noqeri compiler and runtime integration

The compiler need not treat `.nqonl` as executable source. Expose a standard-library module or package, with runtime file I/O, streaming iterators, dynamic values and typed conversion. A compile-time embedding feature may be added separately with explicit syntax and resource limits. The compiler repository owns language bindings and package integration; NQONL owns format behavior.

Illustrative API pseudocode (not verified Noqeri syntax):

```text
import nqonl
for record in nqonl.read("dataset.nqonl"):
    print(record.name)
nqonl.write("output.nqonl", records)
```

Required API semantics: parse one record, encode one record, iterate records from a stream, write an iterable, validate with optional schema, return structured errors with line and byte offset. Support cancellation and backpressure. A native implementation requires verified compiler support for UTF-8, byte buffers, collections, numeric parsing, file I/O and error handling. If unavailable, implement missing runtime capabilities or use a clearly labeled temporary portable core; do not claim full native support until tested.

Dependency direction: Noqeri runtime -> NQONL package; NQNX -> NQONL and NQSV packages. The NQONL format core must not depend on NQNX. Avoid circular build dependencies by separating compiler bootstrap from optional standard-library packages.

## 8. NQNX integration

NQNX should expose format adapters that produce a common record/batch interface. NQONL is suitable for prompt/response pairs, tool calls, labels, metadata and document manifests. NQSV supplies tabular features. NQNX owns tokenization, tensor conversion, batching, shuffling, training and modality-specific processing.

```nqonl
messages=[{role=user content="What is Noqeri?"} {role=assistant content="An AI-native programming language."}]
file=images/cat.jpg label=cat split=train
```

Decode records before applying model-specific chat templates. Do not train on serialization punctuation unless deliberately training a model to produce that format. Preserve binary media externally; resolve relative paths against an approved dataset root and reject traversal. Use content hashes and provenance metadata when appropriate. Split datasets without leakage, validate labels and record schema, and enforce licensing and privacy requirements.

## 9. Interoperability with other formats

| Input | Adapter behavior | Caveats |
|---|---|---|
| JSON / JSONL | Parse object records and encode | Top-level scalars/arrays require explicit wrapper or mapping |
| CSV / TSV | Map header and rows to fields | Types need schema; preserve empty vs null explicitly |
| NQSV | Decode inheritance and schema | Reject incompatible nested values on reverse conversion |
| XLSX / XLS | Extract sheets and typed cells | Preserve sheet names, dates, formulas and cached values as needed |
| Parquet / Arrow | Stream typed batches | Decimal, timestamp and binary types need explicit mapping |
| TXT | One record per line or document | Preserve boundaries and encoding metadata |
| PDF / DOCX | Extract text, tables and layout | OCR for scans; conversion is not lossless document reproduction |
| PNG / JPG / WEBP | Store path, label, dimensions, hash | Keep original binary media |
| WAV / MP3 / MP4 | Store path, transcript, timing, metadata | Decode with modality-specific libraries |

Document/media adapters belong primarily in NQNX or optional converter packages, not the minimal parser. Never claim that extracted text can reconstruct the original PDF or spreadsheet. Use explicit tagged representations for unsupported types when lossless round-trip is required.

## 10. Language bindings and CLI

Expose equivalent APIs in Noqeri, Python, Rust, C/C++, JavaScript/TypeScript, Go and optionally Java/C#. Bindings must share the same test vectors and versioned semantics. A C ABI may expose opaque handles, length-delimited UTF-8 buffers, explicit allocation/free functions and error codes. Do not pass exceptions across ABI boundaries. Python iterators, Rust `Result` and JS async iterators should follow each language's conventions.

Proposed CLI commands (not installed or implemented):

```sh
nqonl validate dataset.nqonl
nqonl convert input.jsonl output.nqonl --from jsonl --to nqonl
nqonl convert input.nqsv output.nqonl --from nqsv --schema schema.json
nqonl index dataset.nqonl
nqonl benchmark dataset.nqonl
```

## 11. Performance and optional storage features

Each record is independent, so workers can partition uncompressed files at LF boundaries. Quoted newlines are escaped, not physical line breaks. Preserve ordering when required and cap worker queues. Streaming requires memory proportional to the largest permitted record plus bounded buffers, not the whole dataset.

Optional `.nqonl.idx` sidecar: store format/index version, source identity, byte offsets, row numbers and optional block hashes. Sparse offsets allow bounded forward scans; dense offsets allow direct access. Verify source identity before reuse; stale indexes must be rebuilt or rejected. Optional checksums detect corruption, not repair it; authenticated manifests are required against malicious modification. Atomic writes and backups support recovery. Sidecars add no bytes to the primary file but consume separate storage.

Optional gzip or Zstandard compression can use conventional suffixes such as `.nqonl.zst`. Random access to compressed streams requires independently compressed blocks or a seekable compression scheme and corresponding index. Never apply uncompressed offsets directly to compressed bytes. Compression is not part of core grammar.

## 12. Size and cost evaluation

For the ASCII sample below, count UTF-8 bytes excluding final LF:

```text
{"id":1,"name":"Noqeri","active":true,"tags":["ai","native"]}
id=1 name=Noqeri active=true tags=[ai native]
```

JSONL: 61 bytes; NQONL: 45 bytes; reduction: 26.23%. With one LF per record, one million identical-length records occupy 62 MB versus 46 MB (decimal units). This is an exact sample calculation, not a representative dataset benchmark.

Benchmark raw and compressed size (including indexes), parse/write throughput, peak memory, random access, parallel scaling, token counts across named tokenizers, and end-to-end NQNX loading. Compare compact JSONL, CSV/TSV for equivalent tabular data, NQSV, Arrow and Parquet where appropriate. Use identical logical records, hardware, versions and compression settings; publish scripts, seeds, warmups and repeated measurements. Report errors and round-trip correctness alongside speed. AI output cost depends on measured tokens and provider pricing; identical decoded training tensors do not automatically reduce GPU computation.

## 13. Security and correctness

Treat every dataset as untrusted data, never executable code. Enforce record size, nesting, field count and numeric length limits. Reject malformed UTF-8, invalid escapes and duplicate keys. Avoid unsafe object-property assignment in JavaScript and formula injection when exporting spreadsheet data. Restrict external file references, bound decompression and archive extraction, and redact sensitive record contents from logs. Fail fast by default; optional skip/quarantine modes must report rejected records and offsets. Use fuzzing and differential tests across bindings.

## 14. Conformance and release gates

- Golden valid/invalid examples covering strings, ambiguous literals, Unicode, nested objects, empty records, numeric precision, line endings and malformed inputs.
- Round-trip JSON object -> NQONL -> JSON object with semantic equality; verify missing/null distinction.
- NQSV conversion tests with inheritance enabled and disabled, typed booleans and incompatible schemas.
- Streaming tests across arbitrary buffer boundaries, large records and parallel partitions.
- Index staleness, checksum failures, truncated files and compression tests.
- Cross-language conformance, reproducible benchmarks and CI on supported platforms.
- No stable release until core grammar, error behavior and native integration tests pass.

Use semantic versioning for software and a separately documented specification version. Breaking grammar changes require a new major specification version and migration guidance. Do not add mandatory headers merely to carry version information; negotiate versions through APIs, manifests or explicit configuration.

## 15. Licensing and governance

`LICENSE` contains the Apache License, Version 2.0 for original implementation, specification, examples and bindings. Third-party code and datasets retain their own licenses. Apache-2.0 includes its own patent license and termination provisions; trademark rights remain separate. Contributions are accepted under Apache-2.0.

## 16. Implementation roadmap

| Phase | Deliverable | Acceptance criteria |
|---|---|---|
| 1 | Specification and fixtures | Grammar and ambiguity rules reviewed |
| 2 | Reference parser and writer | All core conformance and round-trip tests pass |
| 3 | Noqeri native integration | Compiler/runtime capabilities verified; integration tests pass |
| 4 | NQSV/JSONL/CSV/TSV converters | Lossless supported mappings and explicit errors |
| 5 | Language bindings and CLI | Shared conformance suite passes |
| 6 | Streaming, indexing, compression | Bounded memory and verified random access |
| 7 | NQNX adapters | Reproducible training data batches and modality-specific validation |
| 8 | Benchmarks and stable release | Published reproducible results and documented compatibility |

## 17. Status and decisions requiring approval

The standalone repository now contains a pure-Noqeri strict parser, encoder, JSON conversion, bounded byte-stream accumulator and conformance tests. See README.md for the actual API, resource limits, CI evidence and remaining work. The existing Noqeri JavaScript dialect supports extra syntax and is distinct from this strict profile; no silent migration is performed. Optional sidecars, schemas, bindings, NQNX adapters and performance remain roadmap items. No stable release is claimed.

**Design principle:** Minimal by default, unambiguous by design, independent by architecture, extensible through optional tooling.

## 18. NQONLB / NQONLE binary containers

`NQONLB` (Noqeri Object Notation Lines Binary) and `NQONLE` (extreme-compressed mode) pack nested records, conversations, documents, and AI training datasets inside the canonical 64-byte **NQNX G1 container** (`schema_id = 0x4E514F45` `"NQOE"`):

| Section | Content |
|---|---|
| `0x300` | Header metadata (`NQONLB01` / `NQONLE01`, profile ID, mode, block count, record count) |
| `0x301` | **Schema Dictionary**: Field names and interned object key-shape templates (stored once) |
| `0x302` | **Value Dictionary**: Repeated categorical strings (`user`, `assistant`, `system`, `tool`, etc.) |
| `0x303` | **Structural Stream**: Object shape IDs, arrays, type opcodes, and presence flags |
| `0x304` | **Numeric Stream**: Delta + ZigZag packed integers, sequential IDs, token IDs, and floats |
| `0x305` | **Content Stream**: Brotli / Zstandard compressed natural-language text & byte arrays |
| `0x306` | **Record Index**: Random-access per-block offsets for `nqonle_decode_range` |
| `0x307` | **Integrity**: SHA-256 digest over payload sections (paired with NQNX G1 header FNV-1a-64) |

Specialized optimization profiles:
- `NQONLB-General` (`0`): arbitrary nested objects
- `NQONLB-Chat` (`1`): pre-seeded conversation roles & message templates
- `NQONLB-Code` (`2`): source-code AST/text compression
- `NQONLB-Math` (`3`): repeated mathematical structures
- `NQONLB-Text` (`4`): compressed natural-language document storage
- `NQONLB-Train` (`5`): training metadata, token IDs (`nqonle_extract_tokens_i64` direct to NANAA buffers), and sample boundaries

