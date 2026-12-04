# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original expression-root region controls. Compile only."""

price_index = lambda records: {entry.code: entry.price + 3 for entry in records}
active_tags = lambda records: {entry.tag for entry in records if entry.active}
