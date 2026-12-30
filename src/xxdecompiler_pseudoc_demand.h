/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_DEMAND_H
#define XXDECOMPILER_PSEUDOC_DEMAND_H
#include "xxdecompiler_pseudoc_graph.h"

/* A byte or word written into a register keeps the register's other bits,
 * also where the program never looks at them. Rewrites each such INSERT of a
 * finalized graph whose kept bits no operation, no memory write, no call and
 * no return depends on to a zero extension of what was written, and one whose
 * written bits nobody reads to its base. `scratch` is a mask of variables
 * (below 64) nothing reads after a return; fields: a field of an INSERT is taken
 * from its part, and masked values with no demanded bits left become
 * zero. Refreshes the graph on a change. */
bool xdc_demand_simplify(xdc_ir_graph *, uint64_t scratch, bool fields);

#endif
