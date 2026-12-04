# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def build(a,b):
 return [(x,y) for x in a for y in b if x!=y]
