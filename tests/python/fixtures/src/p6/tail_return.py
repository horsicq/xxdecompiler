# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def lookup(container, key, value):
 try:
  return container[key]
 except LookupError:
  container[key] = value
 return value
