# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose_route(parcel):
    try:
        action = parcel.action
    except AttributeError:
        pass
    else:
        return action()
    return parcel.default
