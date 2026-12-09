# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I13: required cases from the review of R9's spelling refusals. Compile only.

- a retained string load discarded as a statement (3.6-3.11: a placeholder-free
  f-string keeps the load anywhere in a body, so it is printed as an f-string;
  3.12+: the compiler drops every string statement, so a retained load has no
  spelling and is refused);
- an expanded-call constant slot beside an unrelated nested function without
  defaults (R9's call_pool skipped its proof on any MAKE_FUNCTION);
- a for-loop latch with its own line that needs a printed continue, beside an
  unrelated continue of another loop (R9's own_line_latches counted globally).
- 3.11: K79's else-latch admission took an else suite ending with an
  unconditional jump back to the entry test of a rotated `while` (R9's
  full-fixture sweep on the merged build: k66/src/blocks.py `while_try`,
  K76 edit jump 17 -> 1; the compiler always ends such a body at the copied
  bottom test).
Each case states its outcome: 'verified', 'refused', or 'safe' (verified or
refused, never an accepted mismatch).
"""
import argparse, ctypes, json, sys
if sys.platform == 'win32':  # a driver crash ends with its code, never a Windows dialog
    ctypes.windll.kernel32.SetErrorMode(ctypes.windll.kernel32.SetErrorMode(0) | 0x0001 | 0x0002 | 0x8000)
from pathlib import Path
HERE = Path(__file__).resolve().parent
MINOR = sys.version_info[1]
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / ('k66' if MINOR <= 10 else 'k76')))
if MINOR <= 10:
    import blockedit as E
else:
    import edits as E
from sweep_batches import run_isolated

SEED = 'i13/sources/review.py'


def expected():
    # Before I13 (merged driver): fstring_late/braces were refused by older
    # constant-statement proofs on 3.6-3.11 and verify on 3.12+ (NOP);
    # positional_helper was accepted with wrong source on 3.10/3.11 and
    # masked_sequence on 3.12/3.13.
    # 3.14 refuses the f-string fixtures by its table-order proof.
    cases = [('fstring_first', 'verified' if MINOR <= 13 else 'safe'),
             ('fstring_late', 'verified' if MINOR in (12, 13) else 'safe'),
             ('fstring_braces', 'verified' if MINOR in (12, 13) else 'safe'),
             ('folded_string', 'safe' if MINOR <= 11 else 'refused'),
             ('plain_sequence', 'verified'),
             # F1: the continue behind the with statement is recovered on 3.12/3.13 (was refused by R9).
             ('masked_sequence', 'verified' if MINOR in (12, 13) else 'safe')]
    if 10 <= MINOR <= 13:
        cases += [('positional_helper', 'refused' if MINOR <= 11 else 'safe'), ('positional_defaults', 'safe')]
    cases = [(SEED, name, ('none',), want) for name, want in cases]
    if MINOR == 11:
        cases += [('k66/src/blocks.py', 'while_try', ('none',), 'verified'),
                  ('k66/src/blocks.py', 'while_try', ('jump', 17, 1), 'refused')]
    return cases


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--list', action='store_true', help='print statuses without judging')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    failures, records = [], []
    for seed, name, mutation, want in expected():
        texts = dict(E.functions(HERE / seed))
        stem = '%02d_%s' % (len(records), name)

        def batch(stem, name, text, part):
            args = [a.driver.resolve(), a.work, stem, name, text, part]
            if MINOR >= 11: args.append(False)
            return E.run_batch(*args)
        rows = [r for result, _ in run_isolated(batch, stem, name, texts[name], [mutation]) for r in result]
        status = rows[0]['status'] if len(rows) == 1 else 'rows=%d' % len(rows)
        ok = (status == 'verified' if want == 'verified' else
              status in ('fallback', 'failed') if want == 'refused' else
              status in ('verified', 'fallback', 'failed'))
        records.append(dict(seed=seed, name=name, mutation=list(mutation), want=want, status=status, rows=rows))
        print('3.%d %-20s want %-8s got %-9s %s' % (MINOR, name, want, status, rows[0].get('reason', '') if rows else ''))
        if not ok:
            failures.append(records[-1])
    (a.work / 'summary.json').write_text(json.dumps(dict(records=records, failures=failures), indent=1) + '\n')
    print('I13 review 3.%d: %d cases, %d failures' % (MINOR, len(records), len(failures)))
    return 0 if a.list or not failures else 1


if __name__ == '__main__':
    raise SystemExit(main())
