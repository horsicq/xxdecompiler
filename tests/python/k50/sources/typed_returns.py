# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(work, flag):
 try:
  work()
 except ValueError:
  if flag:
   return work(flag)
  else:
   return flag
 return None
