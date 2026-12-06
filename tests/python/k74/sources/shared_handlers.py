# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(rows, lock):
    with lock:
        pass
    for row in rows:
        try:
            load(row)
        except KeyError:
            break
        except ValueError:
            note(row)
