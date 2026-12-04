def run(f):
    try:
        x = f()
    except Exception:
        return None
    else:
        return x
