def run(seq):
    for x in seq:
        try:
            if x:
                return None
        finally:
            cleanup()
