'The last statement of a loop body is an if that holds a try statement.'
def f(rows, table):
    for row in rows:
        if row:
            try:
                table[row] = 5
            except KeyError:
                pass
    return table
