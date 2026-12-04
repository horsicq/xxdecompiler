# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def run(f):
 try: f()
 except ValueError: first()
 except TypeError: second()
