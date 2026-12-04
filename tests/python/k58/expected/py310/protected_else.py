def try_branch(action, ready):
    if ready:
        try:
            action('try')
        except ValueError:
            action('recover')
        return None
    action('else')
    return None
def with_branch(action, manager, ready):
    if ready:
        with manager:
            action('with')
    else:
        action('else')
def explicit_none(action, ready):
    if ready:
        try:
            action('try')
        except ValueError:
            action('recover')
        return None
    action('after')
    return None
def nested_branch(action, ready, choice):
    if ready:
        action('first')
        try:
            action('try')
        except ValueError:
            if choice:
                action('recover')
                return None
            return None
        else:
            return None
    action('else')
    return None
def cloned_else_tail(action, a, b, c, value):
    if a:
        try:
            action('first')
        except ValueError:
            pass
        return None
    if b and c:
        action('second')
        return None
    if value is not None:
        if a:
            action('third')
        elif c:
            action('fourth')
        value.result = None
        return None
    return None
