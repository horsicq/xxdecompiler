# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if enabled:
    def chosen(value=4):
        return value + 1
else:
    def alternative(value):
        return value - 1

def factory(seed):
    class Product:
        def read(self, other=2):
            return other
    return Product
