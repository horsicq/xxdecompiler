def consume(sequence, callback):
    match sequence:
        case ([17, token] | [31, token]):
            callback(token)
    callback('done')
    return None
def terminal(sequence, callback):
    match sequence:
        case ([17, token] | [31, token]):
            callback(token)
            return None
