# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def match_value(value):
 match value:
  case Point(x,y) if x>0: return y
