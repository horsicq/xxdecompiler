# Python 2.7 printing and compile-only verification

`src/xxdecompiler_python_py27_print.h` is a private recovery-to-printer contract.
It adds no installed API or ABI. The helpers require a current 2.7 code view,
share the arena, writer, recursion and print-work limits, and return false on
unsupported input. Discard partial output after false, as for the other printers.

K25 and later recovery stages can call:

- `py27_source_active(s)` (static inline): true only when `s` has a code table and
  the current code is a 2.7 view. Shared printers use it as their dispatch guard;
  it is safe for printer unit tests that render without a code table.

- `py27_text` and `py27_identifier`: byte-string metadata, ASCII identifiers,
  2.7 keywords and the `print_function` keyword switch.
- `py27_print_literal`: byte strings, Unicode and type-distinct int/long values.
  Longs always retain `L`, including zero. Byte literals use `b` under
  `unicode_literals`; Unicode literals always use `u`. Non-ASCII characters
  are escaped. Integers outside the Windows 2.7 int range require LONG input;
  they cannot be silently changed from int to long.
  Boolean marshal constants have no direct bool literal in 2.7: True and False
  compile to shadowable name loads. They and standalone Ellipsis are refused.
- `py27_print_print`: zero or more values, optional destination and newline flag.
  The caller proves the full PRINT opcode protocol, destination identity,
  evaluation order and absence of an intervening operation. It refuses statement
  syntax with `print_function` and a zero-value trailing-comma form.
- `py27_print_exec`: body, optional globals, optional locals. Locals require globals.
- `py27_print_backquote`, `py27_print_raise`, `py27_print_except`: legacy syntax.
  Statement helpers include newline; except emits a header ending in a colon.
- `py27_print_parameter`: one PE_NAME/PE_TUPLE positional parameter tree. A later
  definition-recovery stage must prove the unpack prologue, name uniqueness over
  the entire signature, defaults, varargs and closure interface.
- `py27_print_future`: 2.7 future flags for detached/opaque module headers.
  Recovered modules keep their actual proven import instructions and table order.

The common printer dispatches 2.7 text, scalar literals, backquotes, raise and
except syntax to these helpers. K25 owns PRINT/EXEC IR and its dispatch. Later
phases own exception protocols, tuple-parameter recovery and detached definitions.
The helpers never infer those proofs from printable syntax.

`tests/python/compare_code.py` is one oracle for CPython 2.7 and 3.6-3.13.
It reads 8/12/16-byte headers, rejects trailing marshal data, decodes 2.7 1/3-byte
instructions with 16-bit EXTENDED_ARG and instruction-index jump targets, and
retains type-strict constants, exact slots, signatures and native outcome checks.
Line tables, including `co_lnotab`, remain explicitly ignored, as in the 3.x
contract. Python 2 optimization must match the launching interpreter's -O/-OO;
use -E -s -B for 2.7 and -I -B for 3.x. Inputs and outputs are never executed.

Optional CMake cache inputs are `XXDECOMPILER_PYTHON27`,
`XXDECOMPILER_PYTHON_COMPARE_INTERPRETERS` (additional 3.x oracle interpreters),
`XXDECOMPILER_PY27_CONSOLE` and `XXDECOMPILER_PY27_CORPUS`. Machine paths come
from configuration. `tests/python/py27` documents fixture and snapshot commands.
