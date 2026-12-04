def outer(flag):
    def first(x=(1, 2)):
        return x
    def second(x=7):
        return x
    if flag:
        return first
    return second
