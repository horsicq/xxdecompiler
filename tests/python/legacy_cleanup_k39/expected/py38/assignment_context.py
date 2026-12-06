def keep(value):
    if value:
        return 1
    else:
        return 2
def f(operation):
    try:
        result = operation.attribute = operation()
    finally:
        operation.close()
    return result
