# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def collect(values):
 return {x: y for x in values if x for y in expand(x) if y if valid(y)}
