# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def default_message(message=None):
    raise Failure('missing' if message is None else message)

def guarded_message(ready, message=None):
    if not ready:
        raise Failure('not ready' if message is None else message)

def pending_argument(prefix, condition, left, right):
    raise Failure(prefix, left if condition else right)

class Validator:
    def check(self, message=None):
        if self.invalid:
            raise Failure('invalid' if message is None else message)
