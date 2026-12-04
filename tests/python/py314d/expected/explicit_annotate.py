def factory(outer, spare):
    def __annotate__(format=outer, *, extra=outer):
        return outer + format + extra
    return __annotate__
