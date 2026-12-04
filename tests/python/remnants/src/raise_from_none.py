# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
class Lookup:
    def fetch(self, token):
        try:
            item = self.storage[self.encode(token)]
        except KeyError:
            raise KeyError(token) from None
        return self.decode(item)
