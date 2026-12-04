# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
class Options:
    if enabled:
        mapping = {'alpha': 103, 'beta': 107, 'gamma': 109}
    else:
        mapping = None
    following = mapping
    def read(self):
        return self.mapping
