def cleanup(callable):
    try:
        callable()
    except:
        pass
    return 1
