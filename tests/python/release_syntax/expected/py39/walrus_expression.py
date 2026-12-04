def probe(producer):
    result = (saved := producer()) + saved
    return result
