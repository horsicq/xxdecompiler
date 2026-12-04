# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def parse(value):
 try:
  return convert(value)
 except ValueError as error:
  return report(error)
 except:
  return None
