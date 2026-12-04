# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose(writer, enabled):
    if writer.channel >= 2:
        writer.send(upper if enabled else lower)
    else:
        writer.send(left if enabled else right)
