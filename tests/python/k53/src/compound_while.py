# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K53 fixture: a compound while condition whose body ends in an if that
# joins at the end of the body (the cloned latch test).


def skip_spaces(text, stops):
    tokens = []
    while text and text[0] != ';':
        if text[0] in stops:
            tokens.append(text[0])
            text = text[1:]
        else:
            head, text = split_word(text)
            tokens.append(head)
    return tokens, text


def drain(queue, limit):
    while queue and limit > 0:
        if queue[0] is None:
            queue.pop(0)
    return queue


def split_word(text):
    return text[:1], text[1:]
