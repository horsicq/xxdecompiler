# I11 admission after integrating K74 and K75

K74 (3.6/3.7 loop-exit unwind replay in protected code) and K75 (3.6-3.9 loops
with dead or deleted latches, `while not`, assertion-ended suites) touch
disjoint dispatch points: `py_legacy_loops` hands protected 3.6/3.7 code to
`py_legacy_protected_loops` (K74) before K75's latchless close and terminal
loop rules run, and every K75 loop hook requires code without an exception
table. K66's block-stack walk and K74's replay run on K75's loops unchanged.

A K66 block-stack edit sweep over K75's own fixture (`k75/sources`) found
single-fact edits that were accepted with source that does not recompile to
the input. Some were older than both lanes, some were reached through K75's
new shapes. I11 closes them with three compiler facts and one placement fact:

- The 3.6-3.9 peephole pass threads every jump, reachable or not, that names
  an unconditional jump whose final address fits the jump's width. K74's
  width/witness rule (`py_k74_threaded`) now applies to every 3.6-3.9 code
  object, not only protected 3.6/3.7 code. A jump to itself
  (`while True: pass`) is its own threading and is exempt.
- K75's inaccessible loop latch must not name an unconditional jump: the
  pass would have threaded it.
- 3.6-3.9 never keep an unused `True` constant for a constant-test loop. The
  constant-loop exemption of the unused-constant and first-use checks now
  applies to 3.10 and 3.11 only.
- A 3.6/3.7 `while` header directly follows its `SETUP_LOOP`; the
  older-compiler while recovery refuses any other placement.

None of these changed a verified object of the ten-release corpus.
`test_i11.py` (`xxdecompiler_python_i11_36` .. `_39`) keeps the edits as
required refusals with strictly verified controls; the fixture
`i11/sources/plainwhile.py` adds two plain tested loops.

Still open (present in I10, K74 and K75 as well): a conditional jump left on
an unconditional jump whose threading witness is a later jump that already
names the final address (`checked_tail`, jump 8 -> 13 on 3.6/3.7, 7 -> 12 on
3.8/3.9) is accepted with a `continue` that recompiles differently. K74's
witness rule cannot tell it from the compiler's own output without source
replay.
