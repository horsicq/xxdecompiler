# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(work, flag):
 try:
  work()
 except:
  if flag:
   return work(flag)
  work()
 else:
  work(2)
 return flag
