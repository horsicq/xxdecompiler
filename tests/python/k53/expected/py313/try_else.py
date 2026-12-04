def copy_attributes(wrapper, wrapped, names):
    for name in names:
        try:
            value = getattr(wrapped, name)
        except AttributeError:
            continue
        else:
            setattr(wrapper, name, value)
    return wrapper
