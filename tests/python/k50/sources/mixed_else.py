# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(work, flag):
 try:
  work()
 except ValueError:
  work(1)
 except:
  work(2)
 else:
  work(3)
 return flag
