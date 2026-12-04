# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def collect(values):
 result = wrap(1, [x for x in values], {x for x in values}, {x: x for x in values})
 return result
