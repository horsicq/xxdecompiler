def f(x):
    try:
        act(x)
    except Error as e:
        use(e)
    except Other:
        recover(x)
    else:
        good(x)
    done()
    return None
