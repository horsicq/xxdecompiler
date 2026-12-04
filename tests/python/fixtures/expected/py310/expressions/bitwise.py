def bits(a, b):
    return ~a & b | a ^ b << 2
