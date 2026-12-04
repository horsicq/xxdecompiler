# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def run(seq):
 for x in seq:
  try:
   if x: break
  finally: cleanup()
