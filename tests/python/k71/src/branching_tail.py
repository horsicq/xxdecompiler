# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose_branch(parcel, alternate):
    try:
        action = parcel.action
    except AttributeError:
        pass
    else:
        if alternate:
            return action(alternate)
        return action(parcel)
    return parcel.default
