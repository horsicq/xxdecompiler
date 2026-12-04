# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def run(f):
 try: x=f()
 except Exception: return None
 else: return x
