# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Shapes that keep a named fallback: their proof is missing, not their recovery."""


def wide_line(info, enc, err, pack, pad, tail):
    parts = [
        pack(info.get('name', ''), 100, enc, err),
        pad(info.get('mode', 0) & 4095, 8, enc),
        pad(info.get('uid', 0), 8, enc),
        pad(info.get('gid', 0), 8, enc),
        pad(info.get('size', 0), 12, enc),
        pad(info.get('mtime', 0), 12, enc),
        pack(info.get('linkname', ''), 100, enc, err),
        pack(info.get('uname', ''), 32, enc, err),
        pack(info.get('gname', ''), 32, enc, err),
        pad(info.get('devmajor', 0), 8, enc),
        pad(info.get('devminor', 0), 8, enc),
        pack(info.get('prefix', ''), 155, enc, err),
        pad(info.get('atime', 0), 12, enc),
        pad(info.get('ctime', 0), 12, enc),
        pack(info.get('comment', ''), 64, enc, err),
        pack(info.get('charset', ''), 16, enc, err),
        pad(info.get('offset', 0), 12, enc),
        pad(info.get('realsize', 0), 12, enc),
    ]
    return parts, tail[:-364], tail[-357:]


def plain(value):
    return value
