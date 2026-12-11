# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# I16: the K69 publication parent on 3.6-3.8 after K89 recovered the statement behind f's raise:
# the statement behind `continue` keeps f a fallback while both generator children stay structured.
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
    for item in items:
        continue
        tail()
