def f(text, width):
    try:
        lines = text.split(width)
    except TypeError:
        return None
    else:
        lines.reverse()
        return lines
