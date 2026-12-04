# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K42: a conditional value inside a raise whose terminal continuation is copied to both arms.


def unsupported(msg):
    raise ValueError("unsupported" if msg is None else msg)


def closed(msg, default):
    raise OSError(default if not msg else msg)
