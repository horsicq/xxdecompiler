if enabled:
    try:
        prepare()
    except ValueError:
        pass
exports = ['north', 'south', 'west']
def middle():
    return 0
probe('south')
