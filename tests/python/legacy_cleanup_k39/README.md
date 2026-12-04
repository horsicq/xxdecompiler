# K39 compile-only fixtures

These original MIT sources cover shared finally and with suites, normal and pending returns, exception binding cleanup, nested suites, protected loops, handler returns, scalar tuple peaks, keyword tables, and terminal handler raises. Each source has separate native snapshots for py36, py37, py38 and py39.

Run test_legacy_cleanup_k39.py with --driver and --work under the matching interpreter. --write-expected regenerates this family's snapshots after the unchanged strict comparator accepts every structured claim. No source or output is executed.

The explicit gap sets in the test name retained fallbacks: 3.7 folded handler tuple displays; 3.8 pending selectors and some nested table orders; and 3.9 cleanup-copy, nested-manager and implicit-tail shapes. Positive controls require complete verification; mutations require refusal of the affected object. An unrelated structured parent still has to verify independently.

assignment_context also requires its independently recovered keep sibling to remain structured when the new protected assignment is refused. comparison_assert checks that a negated membership assertion cannot publish a changed comparison operand. These retained-gap fixtures still compare every structured object.

compat contains six new diagnostic snapshots selected by protocol_snapshots.json. The selector checks hashes of the historical snapshot, original fixture and replacement. The historical diagnostic snapshots retain their bytes. The existing protocol harness and unchanged comparator continue to check all required coverage.
