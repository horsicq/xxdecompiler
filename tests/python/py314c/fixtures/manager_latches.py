# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def implicit(manager):
    while True:
        with manager:
            step()

def explicit(manager):
    while True:
        with manager:
            step()
        continue

def sequence(manager, values):
    for value in values:
        with manager:
            step(value)
        continue

def tested(manager):
    while ready():
        with manager:
            step()
