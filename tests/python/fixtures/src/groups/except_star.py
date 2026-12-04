# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# min-python: 3.11
def run(f):
 try: f()
 except* ValueError as errors:
  consume(errors)
