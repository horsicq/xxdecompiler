def unsupported(msg):
    raise ValueError('unsupported' if msg is None else msg)
def closed(msg, default):
    raise OSError(default if not msg else msg)
