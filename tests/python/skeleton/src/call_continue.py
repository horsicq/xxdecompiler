# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def f(probe, other):
 while probe():
  if probe():
   continue
  probe(2)
 return None
