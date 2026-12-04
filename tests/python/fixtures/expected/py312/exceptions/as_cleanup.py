def run(f):
    try: f()
    except Exception as error:
        consume(error)
