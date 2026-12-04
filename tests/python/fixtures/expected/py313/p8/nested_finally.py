def f(x):
    try:
        try:
            use(x)
        finally:
            close(x)
    finally:
        done(x)
