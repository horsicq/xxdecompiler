# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def collect(values):
 for value in values:
  try:
   consume(value)
  except ValueError as error:
   if stop(error):
    break
   continue
 return None
