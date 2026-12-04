# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def match_value(value):
 match value:
  case {"key": x, **rest}: return x, rest
