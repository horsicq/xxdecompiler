# Python release syntax

The structured printer uses the input code object's CPython mode. Runtime
results distinguish structured, fallback and failed objects; they never claim
verification. The library does not launch Python. Matching-interpreter test
oracles compile output and compare code objects without executing either one.

## Assignment chains

Recovery can represent an early name store that retains its value as a walrus
node, including when later attribute or subscript targets need instructions to
evaluate their receivers. At an assignment statement, a direct sequence of
these nodes prints as an ordinary chain. Inner name stores precede outer stores
and the statement targets; the value prints once. The conversion retains the
recovered tree, identities, target evaluation order and instruction accounting.
It is bounded to 64 retained name stores and the normal print work/output caps.
An assignment expression used inside another expression still requires 3.8.
Older modes refuse it with `release syntax: assignment expression requires
Python 3.8`. A refused body receives no structured publication credit.

## Printer audit

| Construct | First release | Printer contract |
|---|---|---|
| `:=` | 3.8 | Explicit expression gate; assignment statements use chains. |
| Positional-only `/` | 3.8 | Recovered and detached parameter layouts check their code mode; opaque placeholder signatures omit the separator on earlier modes. |
| F-string debug `=` | 3.8 | Not emitted as a specifier. Literal debug text plus the formatting operation works on earlier f-string releases. F-strings themselves require 3.6. |
| Parenthesized context-manager lists | 3.9 PEG parser, documented in 3.10 | Not emitted. Multiple managers use the established comma form; expression parentheses retain their ordinary meaning. |
| `match` | 3.10 | Statement gate before printing patterns. |
| `except*` | 3.11 | Statement gate before printing exception-group clauses. |
| PEP 695 `type` and generic headers | 3.12 | Statement, type-expression and generic-header gates. |
| Unparenthesized starred tuples in return/yield | 3.8 | Starred return tuples retain parentheses before 3.8. Yield tuple operands already retain parentheses. |
| Async comprehensions | 3.6 | Comprehension/generator clause gates. On 3.6 their placement requires an enclosing async function; outside async functions requires 3.7. Existing protocol recovery can still refuse unsupported bytecode. |
| Arbitrary decorator expressions | 3.9 | Earlier modes admit dotted names and calls on dotted names; other expression forms receive a named refusal. |
| General dict/set unpacking | 3.5 | General unpack nodes have a release gate; all admitted source modes start at 3.6. Dictionary unpack entries use the same release floor. |
| `print` keyword arguments | Python 3 | Ordinary calls and keyword arguments. No Python 2 print statement or redirect syntax is emitted; Python 2 is refused by the existing release policy. |
| Template strings | 3.14 | Explicit template-expression gate; no installed 3.14 compiler is claimed. |

## Compile-only validation

`tests/python/compare_code.py` accepts matching CPython 3.6 through 3.13,
including the 12-byte 3.6 pyc header. Its strict comparison rules are unchanged.
The normal sweep also compiles complete shipped output before withholding
equivalence credit for unknown original compiler settings. A compilation
failure cannot be classified as a checked structured result.

`tests/python/release_syntax.cmake` adds boundary and ordering unit checks,
original grammar/recovery fixtures, and independent comparator mutation checks.
`XXDECOMPILER_PYTHON_SYNTAX_INTERPRETERS` is a semicolon-separated cache list;
it defaults to `XXDECOMPILER_PYTHON_INTERPRETERS` and can additionally include
installed 3.6-3.9 interpreters without changing other suites' release lists.
The fixtures and snapshots live outside the shared legacy inventories.

`tests/python/release_syntax_sweep.py --console EXE --inputs DIR --output DIR`
runs under the input's matching interpreter with `-I -B`, sends every pyc to
the console, and compiles every emitted source, including incomplete output.
It uses four workers and records every input hash, source hash, native report,
refusal, syntax failure and interpreter identity. Unknown original settings
receive syntax evidence only, never equivalence credit.

On 3.7 and 3.8, a literal chunk in a starred tuple can leave scalar slots
behind when the peephole optimizer folds its temporary tuple. Printing that
chunk as an explicit starred tuple would lose those slots. The tuple printer
uses a bounded proof of the preceding constant-pool suffix and its exact
first-use order, then prints the proven literal run without a star. It retains
a dynamic star so the unpacking protocol survives. Ambiguous histories, complex
or container-valued chunks, and proofs exceeding the budget retain the named
fallback `legacy starred tuple has unproven folded constant slots`. General
constant-history recovery remains outside this local legacy spelling check.
The original strict comparator detects the unused-slot difference; it is not
relaxed for this spelling. The tests include duplicate literals, already-used
literals and a native-only mutation reversing the folded pool slots.

Legacy expanded calls also preserve the distinction between ordinary tuple
unpacking and `BUILD_TUPLE_UNPACK_WITH_CALL`. Call argument groups print in the
call context; a call-only tuple escaping into an ordinary expression is refused.
On 3.7-3.9, an implicit empty positional builder and an explicit empty tuple
constant retain different spellings. The new source probes check both forms.

The current 3.9 adapter still refuses `LIST_TO_TUPLE`; the fixtures preserve
that exact diagnostic. This audit adds no opcode recovery for that gap. Five
compiler-proven legacy presentation corrections use the new
`release_syntax/release_call_snapshots.json` overlay, while the existing shared
`release_snapshots.json` remains byte-identical.
