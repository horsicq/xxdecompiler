# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(manager, values, enabled):
    if enabled:
        try:
            if manager is not None:
                with manager:
                    for value in values:
                        use(value)
                    finish(values)
            else:
                for value in values:
                    use(value)
        except ValueError:
            handle(values)
