# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fs, g, q):
    while fs:
        try:
            g(fs)
        except KeyError as e:
            return e
        except Exception:
            q(1)
