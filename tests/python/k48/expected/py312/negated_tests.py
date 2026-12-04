'K48: decisions whose first or inner term is negated.'
def negate(value, context=None):
    if value.special:
        answer = value.check(context=context)
        if answer:
            return answer
    if context is None:
        context = value.context()
    if not value and context.rounding != 'floor':
        answer = value.copy_abs()
    else:
        answer = value.copy_negate()
    return answer.fix(context)
def divide(value, other, difference):
    if not value or (other.infinite() or difference <= -2):
        return 1
    return 2
def scan(history, pointer, reverse, cyclic, bell):
    while True:
        pointer += -1 if reverse else 1
        if pointer < 0 or pointer >= len(history):
            bell()
            if not cyclic and pointer < 0:
                return None
            pass
            return pointer
        if history[pointer]:
            pass
            return pointer
def flags(a, b, c, run):
    if not a and (not b and c):
        run(1)
    if not (not a or b) or c:
        run(2)
        return None
    return None
