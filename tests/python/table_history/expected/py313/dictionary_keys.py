def paired(value, active):
    if active:
        return {'first': value, 'last': 17}
    return {'first': 23, 'last': value}
def keyword_defaults(active):
    if active:
        def child(*, alpha=37, omega=41):
            return alpha + omega
        return child
    def child(*, alpha=43, omega=47):
        return alpha - omega
    return child
