# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
RETAINED = (1 << 64) + 1


class Record:
    value: int
    name: str = 'sample'

    def read(self, default: int = 0) -> int:
        return self.value


def after(value: bytes) -> bytes:
    return value
