# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A test at the tail of an if body that has an else: its false edge is threaded past the else."""


def tail_join(owner, ok, result, index):
    if ok and owner.ok:
        owner.value[index] = result
        if owner.left == 0:
            owner.done(owner.value)
    else:
        owner.ok = False
        owner.value = result
    owner.finish()


def tail_join_or(owner, ok):
    if ok:
        owner.first()
        if owner.x or owner.y:
            owner.second()
    else:
        owner.third()
    return owner


def tail_join_chain(owner, ok):
    if ok:
        owner.first()
        if owner.x and owner.y or owner.z:
            owner.second()
    elif owner.w:
        owner.third()
    else:
        owner.fourth()
    return owner


def tail_join_nested(owner, ok):
    if ok:
        if owner.p:
            owner.first()
            if owner.x:
                owner.second()
        else:
            owner.fifth()
    else:
        owner.third()
    return owner


def empty_if(local):
    if local is not None:
        pass
    return local


def loop_and_join(items, out, strict):
    for item in items:
        if strict:
            item = item.strip()
            if item:
                out.append(item)
        else:
            out.append(item)
    return out
