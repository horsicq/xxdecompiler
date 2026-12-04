# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K53 fixture: constant/name table order of with exits, named handler
# cleanups.


def copy_bytes(source, target):
    """Copy one file to another."""
    with open(source, 'rb') as handle:
        data = handle.read()
    with open(target, 'wb') as handle:
        handle.write(data)
    if data:
        return 'copied'
    return data


def is_folder(path):
    """Whether the path is a folder."""
    try:
        return check_mode(path.stat().st_mode)
    except OSError as error:
        if not ignored(error):
            raise
        return False
    except ValueError:
        return False


def check_mode(mode):
    return mode & 0o170000 == 0o040000


def ignored(error):
    return getattr(error, 'errno', None) in (2, 20)
