# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def invoke(function):
 try:
  function()
 except:
  recover()
