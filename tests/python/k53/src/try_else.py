# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K53 fixture: try/except/else in a loop whose handler leaves the iteration;
# 3.11+ emit the else suite before the handlers.


def copy_attributes(wrapper, wrapped, names):
    for name in names:
        try:
            value = getattr(wrapped, name)
        except AttributeError:
            pass
        else:
            setattr(wrapper, name, value)
    return wrapper
