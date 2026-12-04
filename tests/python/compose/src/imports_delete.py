# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

if flavor == 'alpha':
 from alpha import *
 try:
  from alpha import _optional
 except ImportError:
  pass
 import alpha
 register(alpha)
 del alpha
elif flavor == 'beta':
 from beta import *
 try:
  from beta import _optional
 except ImportError:
  pass
 import beta
 register(beta)
 del beta
else:
 raise ImportError('flavor')
after()
