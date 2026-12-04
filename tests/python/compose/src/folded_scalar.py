# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

if enabled:
 try:
  prepare()
 except ValueError:
  pass
exports = ['north', 'south', 'west']
def middle():
 return 0
probe('south')
