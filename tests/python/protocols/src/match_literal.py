# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 match x:
  case 1: return 10
  case None: return 20
  case True: return 30
  case "a": return 40
  case _: return 0
