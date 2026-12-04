# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def convert(item):
    try:
        result = item.transform()
    except AttributeError:
        if hasattr(item, 'transform'):
            raise
        raise TypeError('missing transformation')
    except TypeError:
        if item.transform is None:
            raise TypeError('missing transformation') from None
        raise
    if result:
        return result
    raise ValueError('empty result')
