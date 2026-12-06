def protected_identity(a, b, ready, effect):
    try:
        if a is b or ready():
            effect()
    except ValueError:
        return 7
    return 3
def protected_membership(a, b, ready, effect):
    try:
        if a not in b or ready():
            effect()
    except ValueError:
        return 7
    return 3
def protected_mixed(first, second, third, effect):
    try:
        if first() or second():
            if third():
                effect()
    except ValueError:
        return 7
    return 3
