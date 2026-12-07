# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Compiler-made counterparts that differ from handler_layout.py in one layout fact.\x0a\x0aEach function compiles to the same ordinary instructions and exception-table\x0arows as a spelling the reducers would choose, except for the fact named in\x0aits comment. Compile-only fixture: nothing here is executed by the tests.\x0a'
def else_comprehension(items, first, second):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # exception handler block precedes an earlier source block: else suite or continuation ownership is not proven
    ...
    # CPython 3.13, first line 13; 132 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 1 (first)
    # 000006  PUSH_NULL
    # 000008  LOAD_CONST 1 (0)
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  LOAD_FAST 0 (items)
    # 000022  GET_ITER
    # 000024  LOAD_FAST_AND_CLEAR 3 (item)
    # 000026  SWAP 2
    # 000028  BUILD_LIST 0
    # 000030  SWAP 2
    # 000032  GET_ITER
    # 000034  FOR_ITER 13 (to 64)
    # 000038  STORE_FAST_LOAD_FAST 51 (item, item)
    # 000040  TO_BOOL
    # 000048  POP_JUMP_IF_TRUE 2 (to 56)
    # 000052  JUMP_BACKWARD 11 (to 34)
    # 000056  LOAD_FAST 3 (item)
    # 000058  LIST_APPEND 2
    # 000060  JUMP_BACKWARD 15 (to 34)
    # 000064  END_FOR
    # 000066  POP_TOP
    # 000068  STORE_FAST 4 (kept)
    # 000070  STORE_FAST 3 (item)
    # 000072  RETURN_CONST 3 (9)
    # 000074  SWAP 2
    # 000076  POP_TOP
    # 000078  SWAP 2
    # 000080  STORE_FAST 3 (item)
    # 000082  RERAISE 0
    # 000084  PUSH_EXC_INFO
    # 000086  LOAD_GLOBAL 0 (ValueError)
    # 000096  CHECK_EXC_MATCH
    # 000098  POP_JUMP_IF_FALSE 11 (to 124)
    # 000102  POP_TOP
    # 000104  LOAD_FAST 2 (second)
    # 000106  PUSH_NULL
    # 000108  LOAD_CONST 2 (1)
    # 000110  CALL 1
    # 000118  POP_TOP
    # 000120  POP_EXCEPT
    # 000122  RETURN_CONST 3 (9)
    # 000124  RERAISE 0
    # 000126  COPY 3
    # 000128  POP_EXCEPT
    # 000130  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 08 2a 00 8e 0a 25 04 9c 06 25 04 aa 12 3f 03
    # exception bytes +16: be 01 3f 03
class Pager:
    def __call__(self):
        self.setup()
        prompt = 'more'
        line = 0
        while True:
            try:
                for index in range(line, line + self.size):
                    print(self.lines[index])
            except IndexError:
                return None
            else:
                line += self.size
                key = None
                while key is None:
                    key = input(prompt)
                    if key not in ('', 'q'):
                        key = None
            if key == 'q':
                return None
            pass
