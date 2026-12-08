# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(value, q):
    try:
        value()
    except StopIteration as exc:
        raise KeyError(exc)
    except RuntimeError as exc:
        q(exc)
    except OSError:
        q(2)
    q(1)
