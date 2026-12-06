# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(items):
    def helper():
        try:
            consume()
        except Error as error:
            use(error)
        except Other:
            recover()
        sum(value for value in items)
        return sum(value + 1 for value in items)
    raise Error
    tail()

raise Error
tail()
