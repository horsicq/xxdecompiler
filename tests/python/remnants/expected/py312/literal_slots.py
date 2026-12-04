def choose(kind, factory):
    if kind not in ('left', 'right'):
        raise ValueError('unknown kind')
    marker = 0
    if kind == 'left':
        return factory(enabled=True, side=kind, marker=marker)
    return factory(enabled=True, side='right', marker=marker)
