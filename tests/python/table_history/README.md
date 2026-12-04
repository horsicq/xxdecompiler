# Table allocation and constant history

Original MIT fixtures, compiled and compared only. Never import or execute a
fixture or emitted source. Each installed CPython 3.10-3.13 interpreter runs
`test_table_history.py --driver DRIVER --work WORK`. Use its
`--update-snapshots` option to generate this family's new snapshots.

The positive fixtures cover omitted slice operands, an explicit None step,
constant dictionary key tuples and keyword defaults, retained None tests,
physical handler order, delegation constants, type-strict folded tuples,
optimizer-folded constant returns and eliminated scalar constant history.
The containing-scope fixture checks that newly recovered parents preserve
an already representable method's ordinary attribute-call protocol.

The negative directory retains source continuation and loop-exit copies
whose table traversal is not proven. Every structured object is still
checked by the unchanged strict unit comparator. Outcomes are separately
snapshotted, including intentional fallbacks.

Discarded scalar conditionals also check that a real LOAD_CONST/POP_TOP
statement survives compiler literal-statement elision. The selected
condition reuses the value's pool slot. Truthy modern histories without a
proven spelling remain fallbacks.

The gate also checks a tiny work budget, an unexplained final constant slot,
an invalid constant operand, a deliberately changed emitted literal, and
the 32-condition scalar-history boundary on 3.10/3.11. All mutations are code
objects used as data. No input or generated program is executed.
