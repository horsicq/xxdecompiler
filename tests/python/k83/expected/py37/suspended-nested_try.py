'Nested try statements around a suspension.'
def f(self, g):
    if not self.db:
        return None
    try:
        try:
            (yield self.kv)
        except:
            pass
    except:
        g()
        raise
    return None
