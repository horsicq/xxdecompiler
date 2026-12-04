def f(x):
    try:
        return x(key=1)
    except ValueError:
        return {'message': x, 'code': 2}
