# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()


class Forward:
    def expanded(self, *args, **kwargs):
        return super().__init__(*args, **kwargs)

    def explicit(self, base, *args):
        return super(base, self).send(*args)


def safe(value):
    return value + 1
