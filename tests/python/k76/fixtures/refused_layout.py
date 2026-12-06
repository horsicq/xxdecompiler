# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compiler-made counterparts that differ from handler_layout.py in one layout fact.

Each function compiles to the same ordinary instructions and exception-table
rows as a spelling the reducers would choose, except for the fact named in
its comment. Compile-only fixture: nothing here is executed by the tests.
"""


# The comprehension belongs to the else suite: its cleanup block is emitted
# before the handler block of the try (3.12 and later).
def else_comprehension(items, first, second):
    try:
        first(0)
    except ValueError:
        second(1)
    else:
        kept = [item for item in items if item]
    return 9


# The else suite continues behind its inner loop, so no try-end marker
# follows that loop (3.12).
class Pager:
    def __call__(self):
        self.setup()
        prompt = 'more'
        line = 0
        while 1:
            try:
                for index in range(line, line + self.size):
                    print(self.lines[index])
            except IndexError:
                break
            else:
                line += self.size
                key = None
                while key is None:
                    key = input(prompt)
                    if key not in ('', 'q'):
                        key = None
                if key == 'q':
                    break
