def mixed_results(obj):
    first = (1 << 20)
    second = (1048576 * 2)
    return first, second
def reused_result(obj):
    first = (1 << 20)
    second = 1048576
    return first, second, True
def power_cache(obj):
    first = (2 ** 31 - 1)
    second = 2147483648
    return first, second
def intrinsic_suffix(obj):
    first = (1 << 20)
    second = -1, (2, 3)
    return first, second
def implicit_none(obj):
    value = (1 << 20)
    obj.value = value
def generator_cache(values):
    return tuple((value + (1 << 32)) % (1 << 32) for value in values)
