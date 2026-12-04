# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

if enabled:
 try:
  from packet import hidden
 except ImportError:
  pass
else:
 marker = 'different'
probe('hidden')
