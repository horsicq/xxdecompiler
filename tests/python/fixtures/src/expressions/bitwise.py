# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def bits(a, b):
 return (~a & b) | (a ^ (b << 2))
