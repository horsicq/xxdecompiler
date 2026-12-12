# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K97 fixture: a conditional try at the end of a loop body; the if's join is the loop latch."""


def visit(nodes, seen):
    for node in nodes:
        if node.live:
            try:
                seen.add(node.key)
            except TypeError:
                pass


def settle(accounts, ledger):
    for account in accounts:
        if account.open and account.balance:
            try:
                ledger.post(account)
            except ValueError:
                ledger.reject(account)


def drain(queue, log):
    while queue:
        item = queue.pop()
        if item.ready:
            try:
                item.run()
            except RuntimeError:
                log.append(item)


def collect(groups, out):
    for group in groups:
        for member in group:
            if member:
                try:
                    out.append(member.value)
                except AttributeError:
                    pass
