# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

if enabled:
 try:
  prepare()
 except ValueError:
  pass
def visit(*, follow=False, directory=None):
 return follow, directory
probe('follow')
