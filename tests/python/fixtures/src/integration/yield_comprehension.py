# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def collect(values):
    yield [item + 1 for item in values]
    yield {item for item in values}
    yield {item: item + 1 for item in values}
