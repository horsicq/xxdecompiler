def probe(owner, producer):
    a = b = owner.value = producer()
    return a
