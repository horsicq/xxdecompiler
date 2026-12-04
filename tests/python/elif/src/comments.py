# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if first:
    one()
else:
    if second:
        # A recovered if body can contain an explicit fallback definition.
        def opaque(value):
            with value:
                try:
                    action()
                finally:
                    if value:
                        cleanup()
    else:
        three()
finish()
