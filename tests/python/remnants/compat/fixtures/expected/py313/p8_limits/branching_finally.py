def run(value):
    try:
        use(value)
    finally:
        if value:
            cleanup(value)
