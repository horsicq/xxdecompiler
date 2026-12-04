# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose(f):
 value = (saved := f()) + saved
 return value
