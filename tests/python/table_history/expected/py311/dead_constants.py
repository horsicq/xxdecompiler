def inactive_return():
    'The late compiler keeps constants from an eliminated return.'
    pass
    return False if False else 23 if 17 else 17
def folded_expression():
    return 29 if True else True
def zero_test():
    'Keep the integer zero distinct from False.'
    pass
    return 0 if 0 else 41 if 37 else 37
