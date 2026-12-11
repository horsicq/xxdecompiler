# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K89: statements that leave a try/finally body (the 3.8 CALL_FINALLY protocol)."""


def call_return(fetch, release):
    try:
        return fetch()
    finally:
        release()


def guarded_return(fetch, release, ready):
    try:
        if ready:
            return fetch(ready)
        release(ready)
    finally:
        release(None)


def value_return(fetch, release, ready):
    try:
        return fetch(1) if ready else fetch(2)
    finally:
        release()


def handler_in_final(fetch, release):
    try:
        fetch()
    finally:
        try:
            release()
        except ValueError:
            pass


def return_and_handler(fetch, release):
    try:
        return fetch()
    finally:
        try:
            release()
        except Exception:
            release(None)


def nested_closed(fetch, release):
    try:
        try:
            fetch()
        finally:
            release(1)
        return fetch(2)
    finally:
        release(3)


def closed_handler(fetch, release):
    try:
        try:
            fetch()
        except KeyError:
            release(0)
        return fetch(2)
    finally:
        release(3)
