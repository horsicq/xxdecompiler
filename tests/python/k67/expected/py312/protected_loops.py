def compound_while(state, gate, emit):
    while state and gate():
        try:
            emit(state)
        except ValueError:
            emit(None)
        state = emit(state)
    return state
