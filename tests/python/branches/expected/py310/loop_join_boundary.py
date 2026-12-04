def nested_exit(read, emit):
    while True:
        token = read()
        if token:
            while True:
                token = read()
                if token == 7:
                    emit(token)
                    break
                if not token:
                    emit(None)
                    break
        elif not token:
            pass
            return token
