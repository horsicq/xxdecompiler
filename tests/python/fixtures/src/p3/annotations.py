# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(a: int,b: list[int]=None,/,c: str="",*args: bytes,d: float=1.0,**kwargs: dict)->tuple:
 return a,b,c,args,d,kwargs
