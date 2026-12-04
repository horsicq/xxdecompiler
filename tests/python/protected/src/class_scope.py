# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
with manager:
    try:
        ping()
    finally:
        if armed:
            done()

class View:
    with manager:
        try:
            ping()
        finally:
            if armed:
                done()

    def read(self):
        return self.__secret
