def folded():
    return 17 if True else None
def conditional(flag):
    return 29 if flag else 31
def with_doc(flag):
    'Keep the docstring slot before folded returns.'
    return 'yes' if flag else 'no'
def comparison(flag):
    if flag:
        return flag is None
    return False if True else None
def nested(flag, other):
    if flag:
        return 37 if other else 41
    return 43
folded_lambda = lambda : 47 if True else None
