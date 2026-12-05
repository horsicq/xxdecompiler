def empty_handler(flag, receiver):
    try:
        value = receiver.value
    except LookupError:
        return None
    if flag:
        receiver.record(value)
    receiver.finish()
def effectful_handler(receiver):
    try:
        value = receiver.value
    except LookupError:
        receiver.failed()
        return None
    receiver.finish(value)
def multiple_handlers(receiver):
    try:
        value = receiver.value
    except LookupError:
        return None
    except ValueError:
        receiver.failed()
        return None
    receiver.finish(value)
def nested_handler(flag, receiver):
    if flag:
        try:
            value = receiver.value
        except LookupError:
            return None
        receiver.finish(value)
def real_else(receiver):
    try:
        value = receiver.value
    except LookupError:
        pass
    else:
        receiver.finish(value)
