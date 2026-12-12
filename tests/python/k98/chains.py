# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K98 fixture: 3.14 chained comparisons and negated decisions before a copied exit."""


class Table:
    def item(self, index):
        if 0 <= index < len(self.rows):
            return self.rows[index]

    def cell(self, row, column):
        if 0 <= row < self.height and 0 <= column < self.width:
            return self.rows[row][column]

    def params(self):
        if not self.channels or not self.width or not self.rate:
            raise ValueError('not all parameters set')
        return self.channels, self.width, self.rate

    def quoted(self):
        data = self.readline()[:-1]
        if len(data) >= 2 and data[0] == data[-1] and data[0] in b'"\'':
            data = data[1:-1]
        else:
            raise ValueError('bad quotes')
        self.append(data)

    def scan(self, limit):
        index = 0
        while 0 <= index < limit:
            index = self.step(index)
        return index

    def params_kept(self):
        if not self.channels or not self.width or self.rate:
            raise ValueError('not all parameters set')
        return self.channels, self.width, self.rate
