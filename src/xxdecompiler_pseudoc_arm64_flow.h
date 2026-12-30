/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PSEUDOC_ARM64_FLOW_H
#define XXDECOMPILER_PSEUDOC_ARM64_FLOW_H
#include <cdisasm/cdisasm_arm.h>
#include <stdbool.h>

/* The source graph follows the successful control transfer. The second
 * register in the two-register forms is a modifier, not a call argument. */
static inline bool xdc_a64_return_name(unsigned name)
{
    return name == CDISASM_ARM_NAME_RET || name == CDISASM_ARM_NAME_RETAA || name == CDISASM_ARM_NAME_RETAB;
}
static inline bool xdc_a64_jump_name(unsigned name)
{
    return name == CDISASM_ARM_NAME_BR || name == CDISASM_ARM_NAME_BRAA || name == CDISASM_ARM_NAME_BRAB ||
           name == CDISASM_ARM_NAME_BRAAZ || name == CDISASM_ARM_NAME_BRABZ;
}
static inline bool xdc_a64_call_name(unsigned name)
{
    return name == CDISASM_ARM_NAME_BLR || name == CDISASM_ARM_NAME_BLRAA || name == CDISASM_ARM_NAME_BLRAB ||
           name == CDISASM_ARM_NAME_BLRAAZ || name == CDISASM_ARM_NAME_BLRABZ;
}
#endif
