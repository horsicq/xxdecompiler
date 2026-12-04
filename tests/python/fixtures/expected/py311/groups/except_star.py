def run(f):
    try: f()
    except* ValueError as errors:
        consume(errors)
