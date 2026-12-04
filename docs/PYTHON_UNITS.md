# Python module units

The version 1 unit API is additive. The existing method API and default file
opens preserve the legacy Python projection, selectors, diagnostics and raw
text. The adapter uses xxbyte's typed marshal reader. It registers each unique
code object in opening-offset order, including objects inside containers.

`xxdecompiler_open_memory` copies the input. Pass NULL options for the same
policy as `open_file`, or initialize `xxdecompiler_open_options` with its exact
size and version 1. `python_unit_input=true` permits text literals up to 16 MiB;
legacy opens retain their 65535-byte text limit. This matters for installed
standard-library data modules. It does not relax UTF-8, layout or bytecode
validation. The console retries this input policy for module requests only.

A Python program exposes one module unit; other program families expose zero
units. Unit info is filled by value, with strings borrowed until close.
Programs and their Python reader are immutable after opening. Concurrent unit
and method decompilation uses independent result storage; closing a program
requires exclusive access. No selected xxbyte formatter state is shared.

Initialize unit options with `{sizeof(options), XXDECOMPILER_UNIT_VERSION}`.
Initialize a fresh result to zero and call `xxdecompiler_unit_result_free`
before reusing it. The result owns its source, per-object qualified names and
entries, also for incomplete modules; these survive closing the program.
Options require the exact supported size and version. Results report their
size and version. Unknown sizes, versions, unit indexes and syntax values fail.

`SOURCE` recovers the bounded P3/P5 subset on CPython 3.10-3.13. A parent
whose own instructions are recovered can stay structured around child fallback
bodies. Known creation sites retain actual names, signatures, defaults,
annotations, decorators, bases, keywords and closure interfaces. A marked body
contains ellipsis and escaped disassembly comments. Descendants hidden inside
an opaque body retain unknown creation sites and receive no structured credit.
If the parent's own instructions or creation sites cannot be represented, that
scope uses the existing explicit unknown-definition fallback presentation.
Incomplete text parses but is not an equivalent module. A failed code object
has a distinct reason, opcode where decodable and offset.

`RAW` assembles the legacy backend's successful per-object text and refusal
comments. `DIS` emits annotated disassembly. Both are incomplete presentations,
not structured output. Each entry reports `structured`, `fallback` or `failed`;
counts and `complete` apply to the unit separately. A successful partial unit
returns `XXDECOMPILER_OK`, with `complete=false`. Whole-unit failures have a
diagnostic and no source. Free every result, including failed results.

Validation uses J1's distinct field/count/index/operand/cache/jump/table/flag
and position diagnostics. Runtime specialised, instrumented and executor
opcodes are refused by name. File validation rejects trailing bytes and
truncated walks. Legacy opens intentionally do not apply strict bytecode
validation. The source pipeline adds normal and exceptional graphs, typed
stack dataflow, value identities, bounded recovery and instruction accounting.

Limits include a 256 MiB input, 128 MiB projection allocation budget, 400000
reader nodes, 16M child slots, 65536 unique code objects, 200000 references,
65 marshal nesting levels, 200000 items per container and 200000 long digits.
String/byte data is capped before allocating. SOURCE/DIS work defaults to 8M
merged instructions per unit; RAW charges raw code units. Total validated code
bytes are capped at 64 MiB. Output defaults to 16 MiB; options can raise it to
256 MiB, and work to 64M. A limit is a refusal, never silent truncation of a
definition. Operand annotations may visibly abbreviate text; these are comments
inside an already incomplete result.

Shared internal helpers are independent of the native IR: a capped arena with
fundamental scalar alignment and bulk destruction; an indented capped writer;
and a graph of up to 512 blocks. Graph analysis computes entry reachability,
dominators, conservative post-dominators, natural-loop membership merged by
header, strict containing loop parents, and reducibility by removing domination
backedges and testing for a DAG. Unreachable nodes have no dominators; nodes
that cannot reach an exit have only themselves as post-dominators. Multiple
terminal blocks act as a common implicit exit. Graph work is capped at 256M
steps. The P3 source backend consumes these graphs. Its release-specific
normalizer retains raw origins and operand flags and expands RETURN_CONST.
Per-object flow uses a separate 64 MiB scratch arena; the module source arena
is capped at 128 MiB. Canonical input is capped at 262144 raw instruction
slots per code object and the stack at 4096 slots. Every expensive recovery
scan charges the module work budget. Unsupported graph or recovery sizes
produce named refusals. See [source recovery](PYTHON_SOURCE.md).

Verification targets are `xxdecompiler_framework`,
`xxdecompiler_python_unit_boundaries`, `xxdecompiler_python_pipeline`,
`xxdecompiler_python_source_312`, `cxdecompiler.python_unit`, and the
existing Python interpreter, library and corpus gates. The legacy snapshot
driver emits deterministic binary records containing method metadata, selector
lookups, resolver results, statuses, diagnostics and full raw text.
