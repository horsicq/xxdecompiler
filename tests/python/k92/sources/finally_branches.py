# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K92 fixture: compiled only (never executed or imported).

def fb_a(self):
    try:
        g()
    finally:
        if self.x:
            h()
        elif self.y:
            k()

def fb_b(self):
    try:
        return g()
    finally:
        if self.x:
            h()

def fb_c(self):
    for i in self:
        try:
            g()
        finally:
            if i:
                h()

def fb_d(self):
    try:
        g()
    finally:
        if self.x:
            h()
    print(2)

def fb_e(self):
    try:
        g()
    except KeyError:
        pass
    finally:
        if self.x:
            h()

def fb_f(self):
    try:
        g()
    finally:
        if self.x:
            return 1

def fb_g2(self):
    try:
        g()
    finally:
        while self.x:
            h()
