# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Isolate resource-limited and uncompilable edit batches before judging them."""
import subprocess


def compare_copy(original, candidate, native_rows):
    """Check every structured descendant and the interfaces of opaque bodies.

    Retain the fully recursive difference as evidence. Opaque descendants
    never receive verification credit, and no parent field is relaxed.
    """
    import compare_code as oracle
    recursive = oracle.compare_objects(original, candidate)
    if recursive['status'] == 'verified' or all(r['outcome'] == 'structured' for r in native_rows):
        return recursive
    unit = dict(code_objects=native_rows, structured=sum(r['outcome'] == 'structured' for r in native_rows))
    outcomes = oracle.comparison_outcomes(original, unit)
    partial = oracle.compare_objects(original, candidate, outcomes)
    if not partial['reason'] and partial['code_objects'][0]['status'] == 'verified':
        partial['status'] = 'verified'
        partial['recursive_mismatch'] = recursive['reason']
    return partial


def _shift(batches, offset):
    """I13: keep each row's copy index relative to the batch the caller passed.

    A split half renumbers its copies from zero; add the half's offset back so
    a row's `i` names the same edit before and after splitting."""
    if offset:
        for rows, _ in batches:
            for r in rows:
                if isinstance(r, dict) and 'i' in r:
                    r['i'] += offset
    return batches


def run_isolated(run_batch, stem, name, text, part):
    try:
        rows, module_status = run_batch(stem, name, text, part)
    except subprocess.TimeoutExpired:
        if len(part) == 1:
            return [([dict(i=0, m=list(part[0]), status='driver_timeout', reason='driver timed out')], 'timeout')]
        middle = len(part) // 2
        return (run_isolated(run_batch, stem + '_a', name, text, part[:middle]) +
                _shift(run_isolated(run_batch, stem + '_b', name, text, part[middle:]), middle))
    poisoned = (module_status == 'does_not_compile' or
                any(r['status'] == 'driver_failed' or
                    'work limit' in str(r.get('reason', '')) for r in rows) or
                bool(rows) and all(r['status'] == 'fallback' and
                                   str(r.get('reason', '')).startswith('input is not compiler output')
                                   for r in rows))
    if poisoned and len(part) > 1:
        middle = len(part) // 2
        return (run_isolated(run_batch, stem + '_a', name, text, part[:middle]) +
                _shift(run_isolated(run_batch, stem + '_b', name, text, part[middle:]), middle))
    return [(rows, module_status)]
