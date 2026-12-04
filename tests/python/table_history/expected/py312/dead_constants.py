def inactive_return():
    'The late compiler keeps constants from an eliminated return.'
    pass
    return 23
def folded_expression():
    return 29 if True else None
def zero_test():
    'Keep the integer zero distinct from False.'
    pass
    return 41
