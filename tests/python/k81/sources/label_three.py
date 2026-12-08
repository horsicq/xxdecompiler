# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x, spawn, log):
    if x:
        try:
            spawn()
        except OSError as e:
            return e
        except KeyError:
            log(1)
        except ValueError as v:
            log(v)
    else:
        log()
    return 0
