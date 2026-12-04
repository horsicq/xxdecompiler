# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(work, flag):
 try:
  return work()
 except ValueError:
  return flag
 except:
  return work(flag)
