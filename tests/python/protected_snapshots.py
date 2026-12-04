# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Hash-checked additive protected-recovery presentation gains."""
import hashlib,json
from pathlib import Path
HERE=Path(__file__).resolve().parent
ENTRIES=json.loads((HERE/'protected/compat.json').read_text(encoding='utf-8'))

def snapshot_path(original):
    entry=ENTRIES.get(original.relative_to(HERE).as_posix())
    if entry is None:return original
    replacement=HERE/entry['snapshot']
    assert hashlib.sha256(original.read_bytes()).hexdigest()==entry['original_sha256'],original
    assert hashlib.sha256(replacement.read_bytes()).hexdigest()==entry['replacement_sha256'],replacement
    return replacement

def recovered(original):
    entry=ENTRIES.get(original.relative_to(HERE).as_posix())
    return entry is not None and entry['status']=='verified'
