# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def assigned_pairs(values):
    result = [left for left, right in values if right]
    return result

def returned_pairs(values):
    return {(left, right) for left, right in values}

def assigned_triples(values):
    result = {left: middle for left, middle, right in values if right}
    return result
