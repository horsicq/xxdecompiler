def copy_attributes(wrapper, wrapped, names):
    for name in names:
        try:
            value = getattr(wrapped, name)
        except AttributeError:
            continue
        setattr(wrapper, name, value)
    return wrapper
