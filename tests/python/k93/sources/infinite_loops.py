# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K93: infinite loops (while True) over try/except and with blocks.
def clear(self):
    try:
        while True:
            self.pop()
    except KeyError:
        pass

def clear2(self):
    try:
        while True:
            self.pop()
    except KeyError:
        pass
    return 5

def q0():
    while True:
        with a:
            print("inside while with")

def q1(x):
    try:
        while 1:
            x = f(x)
            if x:
                break
    except KeyError:
        pass
    return x

def q2():
    while True:
        try:
            f()
        except E:
            pass

def drain(q):
    while True:
        try:
            item = q.get()
        except Empty:
            break
        handle(item)

def drain_return(q):
    while True:
        try:
            item = q.get()
        except Empty:
            return None
        handle(item)

def drain_finally(q):
    while True:
        try:
            item = q.get()
        finally:
            q.done()
        handle(item)
