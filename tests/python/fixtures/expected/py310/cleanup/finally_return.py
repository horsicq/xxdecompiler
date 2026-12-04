def run(f):
    try:
        return f()
    finally:
        cleanup()
