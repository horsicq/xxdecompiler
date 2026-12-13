# K101: CPython 3.14 unverified objects

K101 works on the 3.14 stdlib objects that I18 left unverified (1,331 of 20,655). Every rule is new code in
`src/xxdecompiler_python_k101.c` and `.h`. Each hook returns at once unless the code object is CPython 3.14
(`c->release314` and mode 3.14). All facts below were measured on compiled CPython 3.14.5 source. Nothing was
executed.

## 1. Negated identity/membership branches (`py_k101_inverted_test`)

CPython 3.13 folds `not (a in b)` into `a not in b` (`CONTAINS_OP 1`). 3.14 no longer does this in a jump context.
`if not (a in b): S` compiles to `CONTAINS_OP 0; POP_JUMP_IF_TRUE past S`, and the same holds for `is`. The existing
refusal "inverted identity/membership branch needs a proven positive region" admitted this only through
`py314_inverted_test`, whose `py314_value_input` proof excludes generators, cells, exception tables and nested code.

The K101 rule has four conditions:
- the release is 3.14;
- the jump is a raw `POP_JUMP_IF_TRUE`;
- the operation before it is an unrewritten `IS_OP` or `CONTAINS_OP` with argument 0 or 1;
- its spelling equals the recovered comparison's operator.

The branch then prints as `not (value)`, which means exactly what the bytecode means. Statement context (`!top`) is
still required, as before.

Comprehension filters use the same layout. `(v for v in o if v in s)` jumps over its `JUMP_BACKWARD` with
`POP_JUMP_IF_TRUE`, and the existing comprehension recovery already prints it positively once the branch is admitted.

## 2. While loops whose last statement leaves the loop (`py_k101_tail_while`)

3.14 keeps one top test and never clones it at the latch. Suppose the last statement of the body is `if C: S`, and S
ends in return/raise or falls into the loop exit as a `break`. The compiler then inverts the final decision:

    first: <test>; POP_JUMP_IF_FALSE exit       (or TRUE for "while not ...", or the None tests)
           <body>; <C>; POP_JUMP_IF_TRUE s      (or FALSE for "if not C", or _NONE / _NOT_NONE)
           JUMP_BACKWARD first                  (latch)
    s:     <S>                                  (no jump; frame exit, or falls into exit)
    exit:

`py314_plain_while` needs the latch right before the exit, so it declines this shape. The K101 recovery checks the
following:
- The latch is the last raw `JUMP_BACKWARD` to the header. It dominates the loop, and the loop is natural.
- The final test is the operation right before the latch. It targets the operation right after the latch and has a
  proven Boolean producer (`py314_test_input`). The header test has one too.
- The header condition has no jump and no frame exit. Nothing enters it except at its first operation.
- Nothing from outside the loop enters the body or S. Only the final test enters S, and only at its first operation.
- S has no `FOR_ITER` and no jump that leaves S or goes backward. If S does not end in a frame exit, it ends in the
  break's own line marker, a raw `NOP` (a K76 edit that retargets the header exit to that marker found this rule).
- Body jumps past the exit are `JUMP_FORWARD` to one common continuation. That is not allowed when S falls through.
- With exception entries present, the same protected-loop proofs as `py314_plain_while` must hold (K91, K72, K94).

The body up to the final test must leave exactly the condition value. S is recovered as the suite of
`if <jump condition>`. If S falls through, a `break` closes the suite, and the break owns S's trailing `NOP` line
markers. The ordinary recovery prints such a marker as `pass`, so a trailing `pass` that owns the last marker is
replaced by the `break`.

The hook comes last in the 3.14 while dispatch in `regions.c`, so every earlier proof keeps its precedence.

## 3. Negated tests in 3.14 plain while chains (`loops314.c`, `py_k101_not`)

`while not x:` and `while a and not b:` exit on true: the test is `POP_JUMP_IF_TRUE exit`. `py314_plain_while`'s
`false_test` now also accepts `POP_JUMP_IF_TRUE`, and `predicate` spells it as `not value`. The function only runs on
3.14, and every other check of the chain proof is unchanged.

## 4. Dead unpack stores (`py_k101_dead_store`)

CPython replaces the first of two consecutive `STORE_FAST` of the same local with `POP_TOP`. The target list
`a, _, _ = v` therefore compiles to `UNPACK_SEQUENCE 3; STORE_FAST a; POP_TOP; STORE_FAST _`. 3.12 and 3.13 do the
same, but those releases belong to lane K100, so the rule is gated to 3.14.

The rule applies to a raw `POP_TOP` (argument 0) that pops an unassigned unpack target when it starts or continues a
run of such `POP_TOP`s. The run must end in a `STORE_FAST`, either plain or the first half of `STORE_FAST_STORE_FAST`
or `STORE_FAST_LOAD_FAST`, and that store must take the next unassigned unpack target. The popped target then becomes
that same local.

No other source target compiles to `POP_TOP` inside an unpack target list. Attribute, subscript, starred and nested
targets all have their own operations.

## 5. Returns from an unprotected for loop (`py_k101_for_return`)

`return value` inside a for loop is `SWAP 2; POP_TOP; RETURN_VALUE`, which pops the iterator under the value. When
the code has no exception table at all, this is admitted already. K101 admits the same sequence on 3.14 when the code
has exception entries elsewhere, under these conditions:
- the loop is the innermost one and its header is a raw `FOR_ITER`;
- the three raw operations are exactly that sequence;
- no exception entry covers any operation from the header to the loop's normal exit;
- no handler target lies in that range;
- no jump targets the three operations.

A loop inside a protected suite or a handler keeps its earlier refusal.

## Refusals kept (one-fact near misses, `tests/python/test_k101.py`)

| near miss | differs from | fact | reason kept |
| --- | --- | --- | --- |
| `tail_while collect` | `tail_while drain` | the loop test is an `and` chain | conditional value/stack merge |
| `tail_while nested` | `tail_while advance` | the exit suite holds a for loop | backward jump/continue target |
| `for_return lookup_inside` | `for_return lookup_after` | the loop is inside the except handler | stack/creation-site shape |

The inverted-branch rule has no remaining 3.14 near miss of real compiled code. After the change, no stdlib object
and no fixture reaches that refusal on 3.14. On 3.10-3.13 the old rule is unchanged.
