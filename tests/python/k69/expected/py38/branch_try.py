def f(x):
    if x:
        try:
            act(x)
        except Error:
            recover(x)
    else:
        use(x)
    done()
    return None
