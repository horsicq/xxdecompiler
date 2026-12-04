# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""While loops whose condition starts with a negation."""


def serve(self):
    self.one()
    while not self.closed:
        self.one()


def drain(self, queue):
    while not queue.empty() and self.live:
        self.one(queue)


def settle(self, state):
    while not (state.ready or state.failed):
        self.one(state)


def refill(self, value):
    while not value:
        value = self.one(value)
    return value
