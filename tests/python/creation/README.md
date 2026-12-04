# Opaque creation fixtures

These are original MIT, compile-only sources. Imports and calls are inert
test data. Never execute these sources, their bytecode or generated output.

| Source | Proof |
|---|---|
| `imports.py` | Fused imported calls, conditional/protected import compiler bindings and docstrings. |
| `import_protected.py` | An import protected before the first branch still proves a compiler symbol. |
| `cells.py` | Parent cells, nonlocal stores, lambdas and implicit class cells. |
| `siblings.py` | Repeated named definitions and lambdas, including an opaque first definition. |
| `implicit.py` | Detached generators and child comprehensions, with unknown outer iterables. |
| `implicit_refusal.py` | An opaque first generator keeps the later generator's identity. |
| `implicit_calls.py` | Nested imported attribute calls in a copied generator expression. |

Each source has a snapshot under `expected/{py310,py311,py312,py313}`.
The harness compiles the original on the matching interpreter on every run;
generated pycs stay in the supplied work directory.

Run the matching interpreter with `-I -B ../test_creation.py --driver DRIVER
--work WORK`. Add `--selection SELECTION_DRIVER` for all structured code
selections. Add `--update-snapshots` to regenerate the snapshots through the
project driver. Unit outcomes and the unchanged strict comparator establish
credit; snapshots alone do not.
