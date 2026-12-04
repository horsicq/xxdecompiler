def f(x):
    try:
        use(x)
    except ValueError:
        other(x)
    finally:
        close(x)
