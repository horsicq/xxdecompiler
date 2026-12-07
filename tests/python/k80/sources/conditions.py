# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def disjunction(a, b, use):
    try:
        if a or b:
            use(a)
    except ValueError:
        use(b)
    return a


def nested_disjunction(a, b, c, use):
    try:
        if a or (b and c):
            use(a)
        else:
            use(b)
    except ValueError:
        use(c)
    return a


def protected_return(a, b, use):
    try:
        return use(a if b else 9)
    except ValueError:
        return None


def manager_branch(manager, a, b, use):
    with manager:
        if a or b:
            use(a)
        else:
            use(b)
    return a


def sequential_bare(use, a):
    try:
        value = use(a)
    except:
        return
    try:
        use(value)
    except:
        use(None)


def sequential_typed(use, a):
    try:
        value = use(a)
    except:
        return
    try:
        other = use(value)
    except (ValueError, TypeError):
        return
    use(other)


def comparison_with_comprehension(a, b, c, values, use):
    if a or (b and c):
        use(a)
    return [value + 1 for value in values]


def comprehension_in_try(values, use):
    try:
        return [use(value) for value in values]
    except ValueError:
        return []


def call_after_comprehension(values, flag, use):
    saved = [value + 1 for value in values]
    return use(saved if flag else None)


def tuple_after_comprehension(values, flag, use):
    saved = {value for value in values}
    return (saved, 7 if flag else 8)


def protected_identity(a, b, use):
    try:
        return use(a if a is b else b)
    except ValueError:
        return None


def protected_none(a, use):
    try:
        return use(a if a is None else 9)
    except ValueError:
        return None


def protected_ordered(a, b, use):
    try:
        return use(a if a < b else b)
    except ValueError:
        return None


def protected_checked(use, flag):
    if flag:
        value = use()
    try:
        return use(value if flag else None)
    except ValueError:
        return None
