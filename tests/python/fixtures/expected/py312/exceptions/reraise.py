def run(f):
    try: f()
    except Exception:
        log()
        raise
