def folded():
    return 17 if True else True
def conditional(flag):
    if flag:
        return 29
    return 31
def with_doc(flag):
    'Keep the docstring slot before folded returns.'
    if flag:
        return 'yes'
    return 'no'
def comparison(flag):
    if flag:
        return flag is None
    return False
def nested(flag, other):
    if flag:
        if other:
            return 37
        return 41
    return 43
folded_lambda = lambda : 47 if True else True
