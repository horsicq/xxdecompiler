if first:
    value = 1
elif second:
    value = 2
elif third:
    value = 3
else:
    value = 4
if outer:
    value = 5
else:
    if inner:
        value = 6
    else:
        value = 7
    following()
finish(value)
