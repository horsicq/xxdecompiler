# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(fetch, value):
    try:
        result = fetch(value)
    except LookupError:
        return value
    except ValueError:
        return 13
    else:
        fetch(result)
        return result + 3
