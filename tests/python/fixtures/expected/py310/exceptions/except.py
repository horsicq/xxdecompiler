def run(f):
    try:
        return f()
    except ValueError:
        return None
