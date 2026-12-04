# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Select additive compiler-history snapshots, preserving campaign originals."""
import hashlib
import json
from pathlib import Path
from protected_snapshots import snapshot_path as protected_snapshot, recovered as protected_recovered

HERE = Path(__file__).resolve().parent
ENTRIES = json.loads((HERE/'remnants/compat.json').read_text(encoding='utf-8'))

def snapshot_path(original):
    entry = ENTRIES.get(original.relative_to(HERE).as_posix())
    if entry is None:
        return protected_snapshot(original)
    replacement = HERE/'remnants/compat'/entry['snapshot']
    assert hashlib.sha256(original.read_bytes()).hexdigest() == entry['original_sha256'], original
    assert hashlib.sha256(replacement.read_bytes()).hexdigest() == entry['replacement_sha256'], replacement
    return protected_snapshot(replacement)

def recovered(original):
    entry = ENTRIES.get(original.relative_to(HERE).as_posix())
    return (entry is not None and entry['status'] == 'verified') or protected_recovered(original)
