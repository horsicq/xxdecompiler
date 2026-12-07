'A try/except statement inside a finally suite.'
def f(self, stream):
    try:
        stream.run()
    finally:
        try:
            stream.close()
        except OSError:
            pass
