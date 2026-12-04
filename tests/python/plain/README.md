# K15 plain control flow fixtures

Original MIT sources exercise nested decision entries, conditional operand
tails, compound while conditions, comparison cleanup and terminal for guards.
Sources and decompiled output are compiled only. Verification uses the strict
comparator's explicit native unit report. Snapshots are presentation checks.

Run the matching CPython interpreter with `-I -B tests/python/test_plain.py
--driver <source-driver> --work <scratch-directory>`. Add `--update-snapshots`
only to regenerate this new fixture family's expected files. Four releases,
3.10 through 3.13, have separate snapshot directories.
