# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fs, g):
    for x in fs:
        try:
            g(x)
        except KeyError as e:
            g(e)
        except Exception:
            return 5
