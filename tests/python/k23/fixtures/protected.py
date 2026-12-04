# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def guarded(callback):
    try:
        value = callback()
    except LookupError:
        value = 5
    return value

def multiple(callback):
    try:
        callback()
    except LookupError:
        recover()
    except ValueError:
        alternate()
    else:
        success()
    finish()

def cleanup(callback):
    try:
        callback()
    finally:
        finish()

def managed(manager, callback):
    with manager as resource:
        callback(resource)
    finish()
