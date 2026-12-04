# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 match x:
  case {"x": a, "y": [b, *tail], **rest}: return rest
  case {"z": a}: return a
  case _: return 0
