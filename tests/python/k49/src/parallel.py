# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only fixture.

def parallel2(obj,x,y):
 obj.a,obj.b = x(),y()

def parallel3(obj,x,y,z):
 obj.a,obj.b,obj.c = x(),y(),z()

def parallel_mixed(obj,x,y,z):
 a,obj.b,obj[y()] = x(),y(),z()
 return a

def augmented(obj,k,v):
 obj.a += v
 obj[k] += v
 obj[k:] += v
