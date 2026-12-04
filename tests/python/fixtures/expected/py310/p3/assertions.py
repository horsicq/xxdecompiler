def f(a, b):
    assert a
    assert b, f'''bad {a}'''
    return True
