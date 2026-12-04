# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K42: Boolean and nested tests at a function end (3.10/3.11 copy the implicit exit per predecessor).


class Waiter:
    def refresh(self, event):
        if self.active and self.active.window:
            self.open(False)

    def resume(self):
        if self._paused and len(self._buffer) <= self._limit:
            self._paused = False
            self._transport.resume_reading()

    def notify(self):
        if not self._value:
            self._value = True
            for waiter in self._waiters:
                if not waiter.done():
                    waiter.set_result(True)


def nested_guard(owner):
    item = owner.lookup()
    if item is not None:
        state = item.state
        state.discard(owner)
        if not state:
            item.commit()


def running(store, getpid):
    current, pid = store.pair
    if current is not None and pid == getpid():
        return current


def three_terms(a, b, c, act):
    if a and b and c:
        act()


def either(a, b, act):
    if a or b:
        act()
