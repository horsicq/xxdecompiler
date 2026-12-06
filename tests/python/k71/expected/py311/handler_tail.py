def choose_route(parcel):
    try:
        action = parcel.action
    except AttributeError:
        pass
    else:
        return action()
    return parcel.default
