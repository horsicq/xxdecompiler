def choose_branch(parcel, alternate):
    try:
        action = parcel.action
    except AttributeError:
        pass
    else:
        if alternate:
            return action(alternate)
        return action(parcel)
    return parcel.default
