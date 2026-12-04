# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Pinned diagnostic presentations; historical snapshots keep their bytes."""
import hashlib,json
from pathlib import Path
HERE=Path(__file__).resolve().parent
MANIFEST=HERE/'legacy_cleanup_k39/protocol_snapshots.json'

def protocol_snapshot(original,update=False):
    if not MANIFEST.exists():return original
    entries=json.loads(MANIFEST.read_text(encoding='utf-8'))['entries']
    key=original.relative_to(HERE).as_posix()
    entry=entries.get(key)
    if entry is None:return original
    target=HERE/entry['replacement'];source=HERE/entry['input']
    assert HERE in target.resolve().parents and HERE in source.resolve().parents
    assert hashlib.sha256(original.read_bytes()).hexdigest()==entry['original_sha256'],key
    assert hashlib.sha256(source.read_bytes()).hexdigest()==entry['input_sha256'],key
    if not update:assert hashlib.sha256(target.read_bytes()).hexdigest()==entry['replacement_sha256'],key
    return target

def refresh_protocol_snapshot(original,target):
    if original==target:return
    document=json.loads(MANIFEST.read_text(encoding='utf-8'));key=original.relative_to(HERE).as_posix()
    document['entries'][key]['replacement_sha256']=hashlib.sha256(target.read_bytes()).hexdigest()
    MANIFEST.write_text(json.dumps(document,indent=2)+'\n',encoding='utf-8')
