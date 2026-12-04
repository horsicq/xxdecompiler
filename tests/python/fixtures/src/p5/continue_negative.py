# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def collect(tokens):
 for token in tokens:
  if not token:
   continue
  record(token)
