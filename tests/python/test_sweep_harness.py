# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only tests for the R9 sweep helpers."""
import importlib.util
import marshal
import subprocess
from pathlib import Path
import sys
import unittest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from sweep_batches import compare_copy, run_isolated
import damaged_pyc


class BatchingTests(unittest.TestCase):
    def test_partial_copy_checks_parent_and_structured_children(self):
        def body(text):
            module = compile(text, '<helper-test>', 'exec', dont_inherit=True, optimize=0)
            return next(c for c in module.co_consts if hasattr(c, 'co_code'))
        original = body('def outer():\n def inner():\n  return 7\n return inner\n')
        opaque = body('def outer():\n def inner():\n  pass\n return inner\n')
        native = [dict(outcome='structured'), dict(outcome='fallback')]
        result = compare_copy(original, opaque, native)
        self.assertEqual(result['status'], 'verified')
        self.assertTrue(result['recursive_mismatch'])
        self.assertEqual(result['code_objects'][1]['status'], 'fallback')
        marked = [dict(outcome='structured'), dict(outcome='structured')]
        self.assertEqual(compare_copy(original, opaque, marked)['status'], 'mismatch')
        wrong_parent = body('def outer():\n def inner():\n  pass\n return None\n')
        self.assertEqual(compare_copy(original, wrong_parent, native)['status'], 'mismatch')
        wrong_interface = body('def outer():\n def inner(argument):\n  pass\n return inner\n')
        self.assertEqual(compare_copy(original, wrong_interface, native)['status'], 'mismatch')

    def test_pre_314_slice_type_is_rejected(self):
        with self.assertRaises(damaged_pyc.WalkError):
            damaged_pyc.Walker(b':NNN', '3.13').walk(0)

    def test_isolates_driver_work_and_compilation_failures(self):
        calls = []

        def fake(stem, name, text, part):
            calls.append(tuple(part))
            if len(part) > 2:
                return ([dict(status='driver_failed') for _ in part], 'driver rc 1')
            if len(part) > 1 and 2 in part:
                return ([dict(status='fallback', reason='work limit') for _ in part], 'incomplete')
            if len(part) > 1 and 4 in part:
                return ([dict(status='MISMATCH') for _ in part], 'does_not_compile')
            return ([dict(status='verified', m=x) for x in part], 'compiled')

        batches = run_isolated(fake, 's', 'f', '', list(range(6)))
        self.assertEqual([r['m'] for rows, _ in batches for r in rows], list(range(6)))
        self.assertIn((2,), calls)
        self.assertIn((4,), calls)

    def test_split_keeps_the_original_copy_index(self):
        # I13: rows of a split half keep the index of their edit in the batch the caller passed.
        def fake(stem, name, text, part):
            if len(part) > 1 and 5 in part:
                return ([dict(i=i, m=x, status='fallback', reason='work limit') for i, x in enumerate(part)], 'incomplete')
            if len(part) == 2 and part[0] == 6:
                raise subprocess.TimeoutExpired('driver', 1)
            return ([dict(i=i, m=x, status='verified') for i, x in enumerate(part)], 'compiled')
        batches = run_isolated(fake, 's', 'f', '', list(range(8)))
        rows = [r for rows, _ in batches for r in rows]
        self.assertEqual(sorted(r['i'] for r in rows), list(range(8)))
        self.assertTrue(all(r['i'] == r['m'] for r in rows))

    def test_single_work_limited_copy_remains_refused(self):
        def fake(stem, name, text, part):
            return ([dict(status='fallback', reason='work limit')], 'incomplete')
        self.assertEqual(run_isolated(fake, 's', 'f', '', [1])[0][0][0]['status'], 'fallback')

    def test_whole_input_refusal_does_not_hide_other_copies(self):
        def fake(stem, name, text, part):
            if len(part) > 1 or part[0] == ('bad',):
                return ([dict(status='fallback', reason='input is not compiler output') for _ in part], 'incomplete')
            return ([dict(status='verified', m=part[0])], 'compiled')
        batches = run_isolated(fake, 's', 'f', '', [('bad',), ('good',)])
        self.assertEqual([rows[0]['status'] for rows, _ in batches], ['fallback', 'verified'])

    def test_timeout_is_split_and_a_single_timeout_is_reported(self):
        def fake(stem, name, text, part):
            if len(part) > 1 or part[0] == ('bad',):
                raise subprocess.TimeoutExpired('driver', 1)
            return ([dict(status='verified', m=part[0])], 'compiled')
        batches = run_isolated(fake, 's', 'f', '', [('ok',), ('bad',)])
        self.assertEqual([rows[0]['status'] for rows, _ in batches], ['verified', 'driver_timeout'])


@unittest.skipUnless(sys.version_info >= (3, 14), '3.14 marshal slices')
class SliceTests(unittest.TestCase):
    def test_compiler_slice_and_shared_reference_roundtrip(self):
        code = compile('x = a[1:2]', '<slice>', 'exec')
        shared = slice(1, 2, 3)
        code = code.replace(co_consts=code.co_consts + (shared, shared))
        data = importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code)
        walker, root = damaged_pyc.walk(data, 16, '3.14')
        rebuilt = marshal.loads(damaged_pyc.deref(walker, root))
        self.assertEqual(rebuilt.co_consts, code.co_consts)
        self.assertEqual(rebuilt.co_code, code.co_code)
        self.assertTrue(any(chr(node.type) == ':' for node in walker.nodes))

    def test_truncated_slice_is_rejected(self):
        with self.assertRaises(damaged_pyc.WalkError):
            damaged_pyc.Walker(b':NN', '3.14').walk(0)


if __name__ == '__main__':
    unittest.main()
