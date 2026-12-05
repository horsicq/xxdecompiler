def negative_guard(flag, other, emit):
    if not flag and other:
        try:
            emit(flag)
        except ValueError:
            emit(other)
        return other
    return other
def decision_three(first, second, third, emit):
    if first or (not second or third):
        try:
            emit(first)
        except ValueError:
            emit(second)
        return second
    emit(third)
    return second
