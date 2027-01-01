/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include <xxdecompiler/xxdecompiler_prototypes.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xxdecompiler_prototypes_windows.h"

/* Functions of the C library, POSIX and the Linux and Darwin runtimes, in
 * strcmp order. None that may come back twice (setjmp, vfork), and none that
 * takes or returns a structure by value. */
static const char *const posix_functions[] = {
    "_Exit c!:i", "__assert_fail c!:ppup", "__assert_rtn c!:ppip", "__bzero cv:pz", "__ctype_b_loc cp:", "__ctype_get_mb_cur_max cz:", "__ctype_tolower_loc cp:",
    "__ctype_toupper_loc cp:", "__cxa_atexit ci:ppp", "__cxa_finalize cv:p", "__divdi3 cq:qq", "__errno_location cp:", "__error cp:", "__fdelt_chk cl:l", "__fgets_chk cp:pzip",
    "__fprintf_chk ci:pip.P3", "__fread_chk cz:pzzzp", "__fwprintf_chk ci:pip.W3", "__isoc23_fscanf ci:pp.S2", "__isoc23_scanf ci:p.S1", "__isoc23_sscanf ci:pp.S2",
    "__isoc23_strtol cl:ppi", "__isoc23_strtoll cq:ppi", "__isoc23_strtoul cL:ppi", "__isoc23_strtoull cQ:ppi", "__isoc99_fscanf ci:pp.S2", "__isoc99_scanf ci:p.S1",
    "__isoc99_sscanf ci:pp.S2", "__isoc99_vfscanf ci:ppp", "__isoc99_vscanf ci:pp", "__isoc99_vsscanf ci:ppp", "__longjmp_chk c!:pi", "__maskrune ci:iL", "__memcpy_chk cp:ppzz",
    "__memmove_chk cp:ppzz", "__memset_chk cp:pizz", "__moddi3 cq:qq", "__printf_chk ci:ip.P2", "__read_chk cn:ipzz", "__snprintf_chk ci:pzizp.P5", "__sprintf_chk ci:pizp.P4",
    "__stack_chk_fail c!:", "__stpcpy_chk cp:ppz", "__strcat_chk cp:ppz", "__strcpy_chk cp:ppz", "__strncat_chk cp:ppzz", "__strncpy_chk cp:ppzz", "__strtok_r cp:ppp",
    "__syslog_chk cv:iip.P3", "__tolower ci:i", "__toupper ci:i", "__udivdi3 cQ:QQ", "__umoddi3 cQ:QQ", "__vfprintf_chk ci:pipp", "__vprintf_chk ci:ipp", "__vsnprintf_chk ci:pzizpp", "__vsprintf_chk ci:pizpp",
    "_exit c!:i", "abort c!:", "abs ci:i", "accept ci:ipp", "access ci:pi", "acos cd:d", "acosf cf:f", "acosh cd:d", "alarm cu:u", "asctime cp:p", "asin cd:d", "asinf cf:f",
    "asinh cd:d", "asprintf ci:pp.P2", "atan cd:d", "atan2 cd:dd", "atan2f cf:ff", "atanf cf:f", "atanh cd:d", "atexit ci:p", "atof cd:p", "atoi ci:p", "atol cl:p", "atoll cq:p",
    "basename cp:p", "bcmp ci:ppz", "bcopy cv:ppz", "bind ci:ipu", "bsearch cp:ppzzp", "bzero cv:pz", "calloc cp:zz", "cbrt cd:d", "ceil cd:d", "ceilf cf:f", "chdir ci:p",
    "chmod ci:pu", "chown ci:puu", "clearerr cv:p", "clock cl:", "close ci:i", "closedir ci:p", "connect ci:ipu", "copysign cd:dd", "copysignf cf:ff", "cos cd:d", "cosf cf:f",
    "cosh cd:d", "coshf cf:f", "ctime cp:p", "difftime cd:ll", "dirname cp:p", "dlclose ci:p", "dlerror cp:", "dlopen cp:pi", "dlsym cp:pp", "dprintf ci:ip.P2", "dup ci:i",
    "dup2 ci:ii", "endpwent cv:", "erf cd:d", "err c!:ip.P2", "errx c!:ip.P2", "execv ci:pp", "execve ci:ppp", "execvp ci:pp", "exit c!:i", "exp cd:d", "exp2 cd:d", "expf cf:f",
    "expm1 cd:d", "fabs cd:d", "fabsf cf:f", "fchdir ci:i", "fchmod ci:iu", "fclose ci:p", "fdopen cp:ip", "feof ci:p", "ferror ci:p", "fflush ci:p", "fgetc ci:p", "fgets cp:pip",
    "fgetwc cu:p", "fgetws cp:pip", "fileno ci:p", "flock ci:ii", "floor cd:d", "floorf cf:f", "fmax cd:dd", "fmaxf cf:ff", "fmin cd:dd", "fminf cf:ff", "fmod cd:dd",
    "fmodf cf:ff", "fopen cp:pp", "fork ci:", "fprintf ci:pp.P2", "fputc ci:ip", "fputs ci:pp", "fputwc cu:wp", "fputws ci:pp", "fread cz:pzzp", "free cv:p", "freeaddrinfo cv:p",
    "freopen cp:ppp", "frexp cd:dp", "fscanf ci:pp.S2", "fseek ci:pli", "fstat ci:ip", "fsync ci:i", "ftell cl:p", "ftruncate ci:il", "fwprintf ci:pp.W2", "fwrite cz:pzzp",
    "gai_strerror cp:i", "getaddrinfo ci:pppp", "getc ci:p", "getchar ci:", "getcwd cp:pz", "getegid cu:", "getenv cp:p", "geteuid cu:", "getgid cu:", "gethostbyname cp:p",
    "gethostname ci:pz", "getline cn:ppp", "getopt ci:ipp", "getopt_long ci:ipppp", "getpagesize ci:", "getpeername ci:ipp", "getpgrp ci:", "getpid ci:", "getppid ci:",
    "getpwnam cp:p", "getpwuid cp:u", "getrlimit ci:ip", "getrusage ci:ip", "gets cp:p", "getsockname ci:ipp", "getsockopt ci:iiipp", "gettimeofday ci:pp", "getuid cu:",
    "gmtime cp:p", "gmtime_r cp:pp", "hypot cd:dd", "inet_addr cu:p", "inet_ntop cp:ippu", "inet_pton ci:ipp", "isalnum ci:i", "isalpha ci:i", "isascii ci:i", "isatty ci:i",
    "iscntrl ci:i", "isdigit ci:i", "isgraph ci:i", "islower ci:i", "isprint ci:i", "ispunct ci:i", "isspace ci:i", "isupper ci:i", "iswalpha ci:u", "iswdigit ci:u",
    "iswspace ci:u", "isxdigit ci:i", "kill ci:ii", "labs cl:l", "ldexp cd:di", "link ci:pp", "listen ci:ii", "llabs cq:q", "localtime cp:p", "localtime_r cp:pp", "log cd:d",
    "log10 cd:d", "log10f cf:f", "log1p cd:d", "log2 cd:d", "logf cf:f", "longjmp c!:pi", "lrint cl:d", "lround cl:d", "lseek cl:ili", "lstat ci:pp", "malloc cp:z", "mblen ci:pz",
    "mbrtowc cz:ppzp", "mbstowcs cz:ppz", "mbtowc ci:ppz", "memalign cp:zz", "memccpy cp:ppiz", "memchr cp:piz", "memcmp ci:ppz", "memcpy cp:ppz", "memmem cp:pzpz",
    "memmove cp:ppz", "mempcpy cp:ppz", "memrchr cp:piz", "memset cp:piz", "mkdir ci:pu", "mkstemp ci:p", "mktime cl:p", "mmap cp:pziiil", "modf cd:dp", "modff cf:fp",
    "mprotect ci:pzi", "munmap ci:pz", "nanosleep ci:pp", "nearbyint cd:d", "open ci:pi.O2", "open64 ci:pi.O2", "opendir cp:p", "pause ci:", "pclose ci:p", "perror cv:p", "pipe ci:p", "poll ci:pLi", "popen cp:pp",
    "posix_memalign ci:pzz", "pow cd:dd", "powf cf:ff", "printf ci:p.P1", "pthread_attr_destroy ci:p", "pthread_attr_init ci:p", "pthread_cond_broadcast ci:p",
    "pthread_cond_destroy ci:p", "pthread_cond_init ci:pp", "pthread_cond_signal ci:p", "pthread_cond_wait ci:pp", "pthread_create ci:pppp", "pthread_exit c!:p",
    "pthread_join ci:Lp", "pthread_mutex_destroy ci:p", "pthread_mutex_init ci:pp", "pthread_mutex_lock ci:p", "pthread_mutex_trylock ci:p", "pthread_mutex_unlock ci:p",
    "pthread_once ci:pp", "pthread_self cL:", "putc ci:ip", "putchar ci:i", "putenv ci:p", "puts ci:p", "putwchar cu:w", "qsort cv:pzzp", "raise ci:i", "rand ci:", "rand_r ci:p",
    "random cl:", "read cn:ipz", "readdir cp:p", "readlink cn:ppz", "realloc cp:pz", "reallocarray cp:pzz", "realpath cp:pp", "recv cn:ipzi", "recvfrom cn:ipzipp",
    "regcomp ci:ppi", "regexec ci:ppzpi", "regfree cv:p", "remove ci:p", "rename ci:pp", "rewind cv:p", "rint cd:d", "rmdir ci:p", "round cd:d", "roundf cf:f", "scanf ci:p.S1",
    "select ci:ipppp", "send cn:ipzi", "sendto cn:ipzipu", "setbuf cv:pp", "setenv ci:ppi", "setgid ci:u", "setlocale cp:ip", "setpgid ci:ii", "setrlimit ci:ip", "setsid ci:",
    "setsockopt ci:iiipu", "setuid ci:u", "setvbuf ci:ppiz", "shutdown ci:ii", "sigaction ci:ipp", "sigaddset ci:pi", "sigemptyset ci:p", "sigfillset ci:p", "signal cp:ip",
    "sigprocmask ci:ipp", "sin cd:d", "sincos cv:dpp", "sinf cf:f", "sinh cd:d", "sinhf cf:f", "sleep cu:u", "snprintf ci:pzp.P3", "socket ci:iii", "socketpair ci:iiip",
    "sprintf ci:pp.P2", "sqrt cd:d", "sqrtf cf:f", "srand cv:u", "srandom cv:u", "sscanf ci:pp.S2", "stat ci:pp", "stpcpy cp:pp", "stpncpy cp:ppz", "strcasecmp ci:pp",
    "strcasestr cp:pp", "strcat cp:pp", "strchr cp:pi", "strchrnul cp:pi", "strcmp ci:pp", "strcoll ci:pp", "strcpy cp:pp", "strcspn cz:pp", "strdup cp:p", "strerror cp:i",
    "strftime cz:pzpp", "strlcat cz:ppz", "strlcpy cz:ppz", "strlen cz:p", "strncasecmp ci:ppz", "strncat cp:ppz", "strncmp ci:ppz", "strncpy cp:ppz", "strndup cp:pz",
    "strnlen cz:pz", "strpbrk cp:pp", "strrchr cp:pi", "strsep cp:pp", "strsignal cp:i", "strspn cz:pp", "strstr cp:pp", "strtod cd:pp", "strtof cf:pp", "strtok cp:pp",
    "strtok_r cp:ppp", "strtol cl:ppi", "strtoll cq:ppi", "strtoul cL:ppi", "strtoull cQ:ppi", "strxfrm cz:ppz", "swprintf ci:pzp.W3", "symlink ci:pp", "sysconf cl:i",
    "syslog cv:ip.P2", "system ci:p", "tan cd:d", "tanf cf:f", "tanh cd:d", "tanhf cf:f", "time cl:p", "times cl:p", "tmpfile cp:", "toascii ci:i", "tolower ci:i", "toupper ci:i",
    "towlower cu:u", "towupper cu:u", "trunc cd:d", "truncate ci:pl", "truncf cf:f", "umask cu:u", "uname ci:p", "ungetc ci:ip", "unlink ci:p", "unsetenv ci:p", "usleep ci:u",
    "utime ci:pp", "utimes ci:pp", "vasprintf ci:ppp", "vfprintf ci:ppp", "vprintf ci:pp", "vsnprintf ci:pzpp", "vsprintf ci:ppp", "vsscanf ci:ppp", "wait ci:p", "waitpid ci:ipi",
    "warn cv:p.P1", "warnx cv:p.P1", "wcscat cp:pp", "wcschr cp:pw", "wcscmp ci:pp", "wcscpy cp:pp", "wcslen cz:p", "wcsncmp ci:ppz", "wcsncpy cp:ppz", "wcsrchr cp:pw",
    "wcsstr cp:pp", "wcstombs cz:ppz", "wctomb ci:pw", "wmemcpy cp:ppz", "wmemset cp:pwz", "wprintf ci:p.W1", "write cn:ipz",
};

/* Of a table row "name ct:tt.FN": c the x86-32 convention, t the letters, F
 * what reads the variable arguments (P printf, W wprintf, U wsprintfA,
 * V wsprintfW, S scanf, T wscanf, X scanf_s, Y wscanf_s, O open) and N which parameter it is. */
static bool row_read(const char *row, xxdecompiler_prototype *found)
{
    const char *at = strchr(row, ' ');
    size_t count = 0;
    memset(found, 0, sizeof(*found));
    if (!at || (size_t)(at - row) >= sizeof(found->name)) return false;
    memcpy(found->name, row, (size_t)(at - row));
    found->convention = at[1];
    found->does_not_return = at[2] == '!';
    found->result = at[2] == '!' ? 'v' : at[2];
    for (at += 4; *at && *at != '.'; ++at) {
        if (count == XXDECOMPILER_PROTOTYPE_PARAMETERS) return false;
        found->parameters[count++] = *at;
    }
    if (*at == '.') {
        const char kind = at[1];
        found->variadic = true;
        found->format = kind == 'P' || kind == 'W' ? XXDECOMPILER_FORMAT_PRINTF : kind == 'S' || kind == 'T' ? XXDECOMPILER_FORMAT_SCANF : kind == 'X' || kind == 'Y' ? XXDECOMPILER_FORMAT_SCANF_S
                        : kind == 'U' || kind == 'V' ? XXDECOMPILER_FORMAT_WSPRINTF : kind == 'O' ? XXDECOMPILER_FORMAT_OPEN : XXDECOMPILER_FORMAT_NONE;
        found->format_wide = kind == 'W' || kind == 'T' || kind == 'V' || kind == 'Y';
        if (kind) found->format_parameter = (unsigned char)(at[2] - '0');
    }
    return true;
}
bool xxdecompiler_prototype_find(xxdecompiler_prototype_set set, const char *name, xxdecompiler_prototype *found)
{
    const char *const *rows = set == XXDECOMPILER_PROTOTYPES_WINDOWS ? windows_functions : posix_functions;
    size_t low = 0, high = set == XXDECOMPILER_PROTOTYPES_WINDOWS ? sizeof(windows_functions) / sizeof(*windows_functions) : sizeof(posix_functions) / sizeof(*posix_functions);
    const size_t length = name ? strlen(name) : 0;
    while (length && low < high) {
        const size_t middle = low + (high - low) / 2;
        int order = strncmp(name, rows[middle], length);
        if (!order) order = rows[middle][length] == ' ' ? 0 : -1;
        if (!order) return row_read(rows[middle], found);
        if (order < 0) high = middle;
        else low = middle + 1;
    }
    return false;
}

/* ---- Types and places ---------------------------------------------------- */

xxdecompiler_source_type xxdecompiler_prototype_type(char letter, const xxdecompiler_prototype_target *target)
{
    /* The little-endian 64-bit modes share 64. Big-endian modes also encode byte order. */
    const bool wide = target->mode == 64 ||
                      (target->family == XXDECOMPILER_FAMILY_PPC && target->mode == XXDECOMPILER_PPC_64_BIG) ||
                      (target->family == XXDECOMPILER_FAMILY_MIPS && target->mode == XXDECOMPILER_MIPS_64_BIG) ||
                      (target->family == XXDECOMPILER_FAMILY_SPARC && target->mode == XXDECOMPILER_SPARC_64);
    const bool long_wide = wide && !target->windows;
    xxdecompiler_source_type t = {0};
    switch (letter) {
        case 'b': t.kind = XXDECOMPILER_TYPE_I1; break;
        case 'B': t.kind = XXDECOMPILER_TYPE_U1; break;
        case 'h': t.kind = XXDECOMPILER_TYPE_I2; break;
        case 'H': t.kind = XXDECOMPILER_TYPE_U2; break;
        case 'w': t.kind = target->windows ? XXDECOMPILER_TYPE_U2 : XXDECOMPILER_TYPE_I4; break;
        case 'i': t.kind = XXDECOMPILER_TYPE_I4; break;
        case 'u': t.kind = XXDECOMPILER_TYPE_U4; break;
        case 'l': t.kind = long_wide ? XXDECOMPILER_TYPE_I8 : XXDECOMPILER_TYPE_I4; break;
        case 'L': t.kind = long_wide ? XXDECOMPILER_TYPE_U8 : XXDECOMPILER_TYPE_U4; break;
        case 'n': t.kind = wide ? XXDECOMPILER_TYPE_I8 : XXDECOMPILER_TYPE_I4; break;
        case 'z': t.kind = wide ? XXDECOMPILER_TYPE_U8 : XXDECOMPILER_TYPE_U4; break;
        case 'q': t.kind = XXDECOMPILER_TYPE_I8; break;
        case 'Q': t.kind = XXDECOMPILER_TYPE_U8; break;
        case 'f': t.kind = XXDECOMPILER_TYPE_F4; break;
        case 'd': t.kind = XXDECOMPILER_TYPE_F8; break;
        case 'p': t.is_pointer = true, t.pointee_kind = XXDECOMPILER_TYPE_VOID; break;
        default: break;
    }
    return t;
}
static bool eight_bytes(xxdecompiler_source_type t)
{
    return !t.is_pointer && (t.kind == XXDECOMPILER_TYPE_I8 || t.kind == XXDECOMPILER_TYPE_U8 || t.kind == XXDECOMPILER_TYPE_F8);
}
bool xxdecompiler_prototype_place(const xxdecompiler_prototype *prototype, const char *variable, const xxdecompiler_prototype_target *target,
                                  xxdecompiler_source_parameter *parameters, size_t capacity, size_t *count)
{
    static const unsigned sysv[6] = {7, 6, 2, 1, 8, 9}, microsoft[4] = {1, 2, 8, 9};
    const bool x86 = target->family == XXDECOMPILER_FAMILY_X86, arm = target->family == XXDECOMPILER_FAMILY_ARM, riscv = target->family == XXDECOMPILER_FAMILY_RISCV;
    const bool x64 = x86 && target->mode == XXDECOMPILER_X86_64, x32 = x86 && target->mode == XXDECOMPILER_X86_32;
    const bool a64 = arm && target->mode == XXDECOMPILER_ARM_64, a32 = arm && !a64, rv64 = riscv && target->mode == 64, rv32 = riscv && target->mode == 32;
    const bool win64 = x64 && target->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS;
    const size_t fixed = strlen(prototype->parameters), total = fixed + (variable ? strlen(variable) : 0);
    unsigned integers = 0, floats = 0, slots = 0;
    uint32_t vfp = 0;
    /* A member function of x86-32: in C a __fastcall one, whose second register
     * nobody reads. */
    const bool member = x32 && prototype->convention == 't' && fixed;
    const size_t skipped = member && total > 1 ? 1 : 0;
    const bool sparc = target->family == XXDECOMPILER_FAMILY_SPARC && target->mode == XXDECOMPILER_SPARC_64;
    const bool ppc = target->family == XXDECOMPILER_FAMILY_PPC &&
                     (target->mode == XXDECOMPILER_PPC_32_BIG || target->mode == XXDECOMPILER_PPC_64 || target->mode == XXDECOMPILER_PPC_64_BIG);
    const bool o32 = target->family == XXDECOMPILER_FAMILY_MIPS &&
                     (target->mode == XXDECOMPILER_MIPS_32 || target->mode == XXDECOMPILER_MIPS_32_BIG);
    if (o32 && (total > 4 || prototype->result == 'f' || prototype->result == 'd' ||
                eight_bytes(xxdecompiler_prototype_type(prototype->result, target)))) return false;
    if (rv32 && prototype->variadic) return false;
    if (ppc && total > 8) return false;
    if (sparc && (prototype->variadic || total > 6)) return false;
    if (total + skipped > capacity || (!x64 && !x32 && !arm && !rv64 && !rv32 && !sparc && !ppc && !o32)) return false;
    for (size_t i = 0; i < total; ++i) {
        const char letter = i < fixed ? prototype->parameters[i] : variable[i - fixed];
        const xxdecompiler_source_type type = xxdecompiler_prototype_type(letter, target);
        const bool floating = letter == 'd' || letter == 'f', eight = eight_bytes(type);
        unsigned at;
        if (x32 && member && !i) at = 1; /* ECX */
        else if (x32) at = XXDECOMPILER_SOURCE_X64_STACK0 + slots, slots += eight ? 2 : 1;
        else if (win64) at = i >= 4 ? XXDECOMPILER_SOURCE_X64_STACK0 + (unsigned)i : floating ? XXDECOMPILER_SOURCE_X64_XMM0 + (unsigned)i : microsoft[i];
        else if (x64) at = floating ? floats < 8 ? XXDECOMPILER_SOURCE_X64_XMM0 + floats++ : XXDECOMPILER_SOURCE_X64_STACK0 + slots++
                                    : integers < 6 ? sysv[integers++] : XXDECOMPILER_SOURCE_X64_STACK0 + slots++;
        else if (a64) {
            /* Apple puts every variable argument on the stack, one word each,
             * and packs the fixed ones there; Windows gives a variadic
             * function no floating register. */
            if (target->apple && i >= fixed) at = XXDECOMPILER_SOURCE_X64_STACK0 + slots++;
            else if (floating && !(target->windows && prototype->variadic)) {
                if (floats == 8 && target->apple) return false;
                at = floats < 8 ? XXDECOMPILER_SOURCE_X64_XMM0 + floats++ : XXDECOMPILER_SOURCE_X64_STACK0 + slots++;
            } else if (integers < 8) at = integers++;
            else if (target->apple) return false;
            else at = XXDECOMPILER_SOURCE_X64_STACK0 + slots++;
        } else if (o32) {
            if (floating || eight) return false;
            at = integers++; /* a0..a3 in the o32 lifter. */
        } else if (ppc) { /* A pair, or an unnamed floating argument, needs its own placement. */
            if (floating && prototype->variadic) return false;
            if (!floating && eight && target->mode == XXDECOMPILER_PPC_32_BIG) return false;
            at = floating ? XXDECOMPILER_SOURCE_X64_XMM0 + floats++ : target->mode == XXDECOMPILER_PPC_32_BIG ? integers++ : (unsigned)i;
        } else if (sparc) { /* V9 floating and integer arguments share slot numbers. */
            at = (floating ? XXDECOMPILER_SOURCE_X64_XMM0 : 0) + (unsigned)i;
        } else if (rv64 || rv32) {
            if (rv32 && eight && !floating) return false; /* Would span two registers. */
            if (floating && i < fixed && !prototype->variadic && floats < 8) at = XXDECOMPILER_SOURCE_X64_XMM0 + floats++;
            else if (integers < 8 && !(floating && i < fixed)) at = integers++;
            else return false;
        } else if (a32) {
            if (floating && target->hard_float && !prototype->variadic) {
                const unsigned width = letter == 'd' ? 2 : 1, mask = width == 2 ? 3 : 1;
                for (at = 0; at < 16 && (vfp >> at & mask); at += width) {
                }
                if (at >= 16) return false;
                vfp |= mask << at;
                at += XXDECOMPILER_SOURCE_X64_XMM0;
            } else if (floating || eight) return false; /* A pair of registers. */
            else at = integers < 4 ? integers++ : XXDECOMPILER_SOURCE_X64_STACK0 + slots++;
        } else return false;
        if (at > XXDECOMPILER_SOURCE_X64_STACK15 || slots > 16) return false;
        const size_t place = i ? i + skipped : 0;
        memset(parameters + place, 0, sizeof(parameters[place]));
        parameters[place].register_index = at;
        parameters[place].type = type;
        if (letter == 'p' && i < fixed && i < XXDECOMPILER_PROTOTYPE_PARAMETERS) {
            const char kind = prototype->pointer_kinds[i];
            if (kind == 'a' || (target->windows && (kind == 'h' || kind == 'w'))) parameters[place].pointer_kind = kind;
        }
    }
    if (skipped) {
        memset(parameters + 1, 0, sizeof(parameters[1]));
        parameters[1].register_index = 2;
        parameters[1].type.kind = XXDECOMPILER_TYPE_U4;
        parameters[1].unread = true;
    }
    *count = total + skipped;
    return true;
}
bool xxdecompiler_prototype_describe(const xxdecompiler_prototype *prototype, const xxdecompiler_prototype_target *target, uint64_t address,
                                     xxdecompiler_source_parameter *parameters, size_t capacity, xxdecompiler_source_callee *callee)
{
    const bool x86 = target->family == XXDECOMPILER_FAMILY_X86, arm = target->family == XXDECOMPILER_FAMILY_ARM;
    size_t count = 0;
    memset(callee, 0, sizeof(*callee));
    if (!xxdecompiler_prototype_place(prototype, NULL, target, parameters, capacity, &count)) return false;
    /* RISC-V gives back a floating result in fa0, ARM's soft convention in R0. */
    if (arm && target->mode != XXDECOMPILER_ARM_64 && !target->hard_float && (prototype->result == 'd' || prototype->result == 'f')) return false;
    callee->address = address;
    callee->name = prototype->name;
    callee->parameters = count ? parameters : NULL;
    callee->parameter_count = count;
    callee->return_type = xxdecompiler_prototype_type(prototype->result, target);
    callee->does_not_return = prototype->does_not_return;
    callee->variadic = prototype->variadic;
    callee->format = prototype->format;
    callee->format_parameter = prototype->format_parameter;
    callee->format_wide = prototype->format_wide;
    callee->clobbered_registers = !x86 ? arm ? target->mode == XXDECOMPILER_ARM_64 ? UINT64_C(0x4007ffff) : UINT64_C(0x500f) : target->family == XXDECOMPILER_FAMILY_SPARC ? UINT64_C(0x07f0003f) : target->family == XXDECOMPILER_FAMILY_PPC ? UINT64_C(0x40000fff) : UINT64_C(0x4000feff)
                                  : target->mode == XXDECOMPILER_X86_32 ? UINT64_C(7)
                                  : target->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS ? UINT64_C(0xf07) : UINT64_C(0xfc7);
    if (target->family == XXDECOMPILER_FAMILY_MIPS) callee->clobbered_registers = UINT64_C(0x5c03feff);
    callee->memory_effects = XXDECOMPILER_SOURCE_MEMORY_READ | XXDECOMPILER_SOURCE_MEMORY_WRITE | XXDECOMPILER_SOURCE_MEMORY_UNKNOWN;
    if (x86 && target->mode == XXDECOMPILER_X86_32 && (prototype->convention == 's' || prototype->convention == 't') && !prototype->variadic)
        for (size_t i = 0; i < count; ++i)
            if (parameters[i].register_index >= XXDECOMPILER_SOURCE_X64_STACK0) callee->stack_pop += eight_bytes(parameters[i].type) ? 8 : 4;
    return true;
}

/* ---- Formats ------------------------------------------------------------- */

static uint32_t unit_at(const uint8_t *text, size_t size, unsigned unit, size_t index)
{
    uint32_t c = 0;
    if (size / unit <= index) return UINT32_MAX;
    for (unsigned i = 0; i < unit; ++i) c |= (uint32_t)text[index * unit + i] << (8 * i);
    return c;
}
bool xxdecompiler_format_arguments(xxdecompiler_format_kind kind, bool windows, const uint8_t *text, size_t size, unsigned unit,
                                   char arguments[XXDECOMPILER_PROTOTYPE_ARGUMENTS + 1])
{
    const bool sized = kind == XXDECOMPILER_FORMAT_SCANF_S, scan = sized || kind == XXDECOMPILER_FORMAT_SCANF, small = kind == XXDECOMPILER_FORMAT_WSPRINTF;
    size_t count = 0, at = 0;
    arguments[0] = 0;
#define NEXT unit_at(text, size, unit, at)
#define TAKE(letter) do { if (count == XXDECOMPILER_PROTOTYPE_ARGUMENTS) return false; arguments[count++] = (letter); arguments[count] = 0; } while (0)
    if ((unit != 1 && unit != 2 && unit != 4) || (kind != XXDECOMPILER_FORMAT_PRINTF && !scan && !small)) return false;
    for (;;) {
        uint32_t c = NEXT;
        char width = 0; /* 'q' 64-bit, 'z' of a pointer, 'l' long, 'i' int. */
        bool skipped = false;
        if (c == UINT32_MAX) return false; /* No terminator. */
        ++at;
        if (!c) return true;
        if (c != '%') continue;
        if (NEXT == '%') {
            ++at;
            continue;
        }
        if (scan && NEXT == '*') skipped = true, ++at;
        while (!scan && (NEXT == '-' || NEXT == '+' || NEXT == ' ' || NEXT == '#' || NEXT == '0' || (NEXT == '\'' && !windows))) ++at;
        if (!scan && NEXT == '*') {
            if (small) return false;
            ++at;
            TAKE('i');
        } else while (NEXT >= '0' && NEXT <= '9') ++at;
        if (NEXT == '$') return false; /* Numbered arguments. */
        if (!scan && NEXT == '.') {
            ++at;
            if (NEXT == '*') {
                if (small) return false;
                ++at;
                TAKE('i');
            } else while (NEXT >= '0' && NEXT <= '9') ++at;
        }
        for (bool more = true; more;) {
            c = NEXT;
            if (c == 'h') ++at;
            else if (c == 'l') {
                ++at;
                if (NEXT == 'l') ++at, width = 'q';
                else width = 'l';
                more = false;
            } else if (c == 'j') ++at, width = 'q', more = false;
            else if (c == 'z' || c == 't') ++at, width = 'z', more = false;
            else if (c == 'q' && !windows) ++at, width = 'q', more = false;
            else if (c == 'w' && windows) ++at, more = false; /* A wide character or string. */
            else if (c == 'I' && windows) {
                ++at;
                width = 'z';
                if (NEXT == '6' && unit_at(text, size, unit, at + 1) == '4') at += 2, width = 'q';
                else if (NEXT == '3' && unit_at(text, size, unit, at + 1) == '2') at += 2, width = 'i';
                more = false;
            } else more = false;
        }
        if (scan && NEXT == 'L') ++at;
        c = NEXT;
        ++at;
        if (scan) {
            if (c == '[') {
                /* The set: a ']' that comes first is a member of it. */
                if (NEXT == '^') ++at;
                if (NEXT == ']') ++at;
                while (NEXT != ']') {
                    if (NEXT == UINT32_MAX || !NEXT) return false;
                    ++at;
                }
                ++at;
            } else if (c >= 128 || !c || !strchr("diouxXeEfFgGaAcsCSpn", (int)c)) return false;
            if (!skipped) TAKE('p');
            if (sized && !skipped && strchr("[cCsS", (int)c)) TAKE('u');
            continue;
        }
        switch (c) {
            case 'd':
            case 'i': TAKE(width == 'q' ? 'q' : width == 'z' ? 'n' : width == 'l' ? 'l' : 'i'); break;
            case 'o':
            case 'u':
            case 'x':
            case 'X': TAKE(width == 'q' ? 'Q' : width == 'z' ? 'z' : width == 'l' ? 'L' : 'u'); break;
            case 'c':
            case 'C': TAKE('i'); break; /* wint_t is no wider. */
            case 's':
            case 'S':
            case 'p': TAKE('p'); break;
            case 'n':
                if (small) return false;
                TAKE('p');
                break;
            case 'Z':
                if (!windows) return false;
                TAKE('p');
                break;
            case 'e':
            case 'E':
            case 'f':
            case 'F':
            case 'g':
            case 'G':
            case 'a':
            case 'A':
                if (small || width == 'q' || width == 'z') return false;
                TAKE('d');
                break;
            case 'm':
                if (windows) return false;
                break;
            default: return false; /* 'L' as well: a long double. */
        }
    }
#undef NEXT
#undef TAKE
}

/* ---- C text -------------------------------------------------------------- */

typedef struct reader {
    const char *at;
    const char *error;
    bool ne;
} reader;
static void blanks(reader *r)
{
    while (*r->at == ' ' || *r->at == '\t' || *r->at == '\r' || *r->at == '\n') ++r->at;
}
static bool symbol(reader *r, char c)
{
    blanks(r);
    if (*r->at != c) return false;
    ++r->at;
    return true;
}
static bool identifier(reader *r, char word[128])
{
    size_t n = 0;
    blanks(r);
    if (!isalpha((unsigned char)*r->at) && *r->at != '_') return false;
    while (isalnum((unsigned char)r->at[n]) || r->at[n] == '_') ++n;
    if (n >= 128) return false;
    memcpy(word, r->at, n);
    word[n] = 0;
    r->at += n;
    return true;
}
static bool among(const char *word, const char *list)
{
    const size_t n = strlen(word);
    for (const char *at = list; (at = strstr(at, word)) != NULL; at += n)
        if ((at == list || at[-1] == ' ') && (at[n] == ' ' || !at[n])) return true;
    return false;
}
/* An attribute after `__attribute__` or `__declspec`, its brackets included. */
static bool attribute(reader *r, xxdecompiler_prototype *p)
{
    int depth = 0;
    char word[128];
    if (!symbol(r, '(')) return false;
    for (depth = 1; depth;) {
        if (identifier(r, word)) {
            if (!strcmp(word, "noreturn") || !strcmp(word, "__noreturn__")) p->does_not_return = true;
            else if (!strcmp(word, "format") || !strcmp(word, "__format__")) {
                char kind[128];
                if (!symbol(r, '(') || !identifier(r, kind) || !symbol(r, ',')) return false;
                p->format = among(kind, "printf __printf__ gnu_printf ms_printf wprintf") ? XXDECOMPILER_FORMAT_PRINTF : among(kind, "scanf __scanf__ gnu_scanf ms_scanf wscanf") ? XXDECOMPILER_FORMAT_SCANF : XXDECOMPILER_FORMAT_NONE;
                p->format_wide = kind[0] == 'w';
                p->format_parameter = (unsigned char)strtoul(r->at, (char **)&r->at, 10);
                if (symbol(r, ',')) (void)strtoul(r->at, (char **)&r->at, 10);
                if (!symbol(r, ')')) return false;
            }
        } else if (symbol(r, '(')) ++depth;
        else if (symbol(r, ')')) --depth;
        else if (!*r->at) return false;
        else ++r->at;
    }
    return true;
}
/* The conventions and attributes that may stand before a declarator. */
static bool decoration(reader *r, const char *word, xxdecompiler_prototype *p)
{
    if (r->ne && among(word, "__far _far FAR")) return true;
    if (r->ne && among(word, "__pascal _pascal pascal WINAPI CALLBACK APIENTRY PASCAL")) p->convention = 'P';
    else if (among(word, "__stdcall _stdcall WINAPI CALLBACK APIENTRY PASCAL NTAPI WSAAPI")) p->convention = 's';
    else if (among(word, "__cdecl _cdecl cdecl WINAPIV CDECL")) p->convention = 'c';
    else if (among(word, "_Noreturn __noreturn noreturn")) p->does_not_return = true;
    else if (!strcmp(word, "__attribute__") || !strcmp(word, "__declspec")) {
        if (!attribute(r, p)) r->error = "an attribute that does not end";
    } else if (among(word, "__fastcall _fastcall __vectorcall __thiscall __watcall __pascal")) r->error = "only __cdecl and __stdcall can be stated";
    else return false;
    return true;
}
/* The letter of a type name, 0 for one that is not known. */
static char named_type(const char *word)
{
    static const struct {
        char letter;
        const char *names;
    } types[] = {
        {'v', "VOID"},
        {'b', "int8_t INT8 CCHAR CHAR"},
        {'B', "uint8_t bool _Bool BYTE UCHAR BOOLEAN UINT8"},
        {'h', "int16_t SHORT INT16 VARIANT_BOOL"},
        {'H', "uint16_t WORD USHORT UINT16 ATOM LANGID char16_t"},
        {'w', "wchar_t WCHAR OLECHAR"},
        {'i', "int32_t __time32_t BOOL INT INT32 LONG32 pid_t"},
        {'u', "uint32_t UINT UINT32 ULONG32 DWORD32 COLORREF LCID uid_t gid_t mode_t socklen_t useconds_t char32_t"},
        {'l', "LONG HRESULT NTSTATUS LSTATUS SCODE clock_t off_t"},
        {'L', "ULONG DWORD LCTYPE ACCESS_MASK"},
        {'q', "int64_t __time64_t LONGLONG INT64 LONG64 intmax_t"},
        {'Q', "uint64_t ULONGLONG UINT64 ULONG64 DWORD64 DWORDLONG uintmax_t"},
        {'n', "ssize_t ptrdiff_t intptr_t INT_PTR LONG_PTR SSIZE_T LRESULT LPARAM"},
        {'z', "size_t uintptr_t UINT_PTR ULONG_PTR DWORD_PTR SIZE_T WPARAM SOCKET"},
        {'d', "DOUBLE"},
        {'f', "FLOAT"},
        {'p', "HANDLE HWND HMODULE HINSTANCE HDC HKEY HICON HCURSOR HMENU HBRUSH HPEN HFONT HBITMAP HGDIOBJ HGLOBAL HLOCAL HRSRC HHOOK HDROP HACCEL HPALETTE HRGN HMONITOR SC_HANDLE HDESK HWINSTA PVOID LPVOID "
              "LPCVOID LPSTR LPCSTR PSTR PCSTR LPWSTR LPCWSTR PWSTR PCWSTR LPTSTR LPCTSTR BSTR LPDWORD PDWORD LPBOOL PBOOL LPBYTE PBYTE LPWORD PWORD LPINT PINT LPLONG PLONG PULONG PHANDLE LPHANDLE PHKEY FARPROC "
              "WNDPROC DLGPROC LPUNKNOWN LPMSG LPRECT LPOVERLAPPED LPSECURITY_ATTRIBUTES va_list __builtin_va_list"},
    };
    for (size_t i = 0; i < sizeof(types) / sizeof(*types); ++i)
        if (among(word, types[i].names)) return types[i].letter;
    return 0;
}
/* The specifiers and stars of a type: its letter. *unknown is the name of one
 * that is only usable behind a pointer. */
static char type_read(reader *r, char unknown[128], xxdecompiler_prototype *decorated, char *pointer_kind,
                      xxdecompiler_typedef_fn lookup, const void *user, uint32_t *ref)
{
    bool immutable = false, is_volatile = false;
    char alias = 0;
    unsigned longs = 0, shorts = 0, chars = 0, ints = 0, unsigneds = 0, signeds = 0, named = 0;
    const char *ms_integer = NULL;
    char letter = 0;
    unknown[0] = 0;
    for (;;) {
        char word[128];
        const char *const before = r->at;
        if (!identifier(r, word)) break;
        if (among(word, "const CONST")) { immutable = true; continue; }
        if (!strcmp(word, "volatile")) { is_volatile = true; continue; }
        if (among(word, "restrict __restrict __restrict__ register extern static IN OUT")) continue;
        if (!strcmp(word, "unsigned")) ++unsigneds;
        else if (!strcmp(word, "signed")) ++signeds;
        else if (!strcmp(word, "long")) ++longs;
        else if (!strcmp(word, "short")) ++shorts;
        else if (!strcmp(word, "char")) ++chars;
        else if (!strcmp(word, "int")) ++ints;
        else if (among(word, "__int8 __int16 __int32 __int64")) {
            /* These are integer specifiers. A sign may precede or follow them. */
            ms_integer = !strcmp(word, "__int8") ? "bB" : !strcmp(word, "__int16") ? "hH" : !strcmp(word, "__int32") ? (r->ne ? "lL" : "iu") : "qQ";
            ++named;
        }
        else if (among(word, "void float double") && !named && !(unsigneds + signeds + shorts + chars + ints)) letter = word[0], ++named;
        else if (among(word, "struct union enum") && !named) {
            if (!identifier(r, unknown)) {
                r->error = "a structure without a name";
                return 0;
            }
            letter = !strcmp(word, "enum") ? 'i' : 0;
            if (letter) unknown[0] = 0;
            ++named;
        } else if (decoration(r, word, decorated)) {
            if (r->error) return 0;
        } else if (named || longs + shorts + chars + ints + unsigneds + signeds) {
            r->at = before; /* The declared name. */
            break;
        } else {
            letter = named_type(word);
            if (among(word, "LPCSTR PCSTR")) alias = 'a';
            else if (among(word, "LPCWSTR PCWSTR")) alias = 'w';
            else if (!strcmp(word, "HWND")) alias = 'h';
            /* A 16-bit int is a word, including INT and BOOL. Preserve
             * explicitly sized dwords and distinguish Win16 handles
             * from far pointers before the generic aliases merge them. */
            if (r->ne) {
                if (among(word, "int32_t __time32_t INT32 LONG32 LRESULT LPARAM")) letter = 'l';
                else if (among(word, "uint32_t UINT32 ULONG32 DWORD32 COLORREF LCID char32_t")) letter = 'L';
                else if (among(word, "HANDLE HWND HMODULE HINSTANCE HDC HKEY HICON HCURSOR HMENU HBRUSH HPEN HFONT HBITMAP HGDIOBJ HGLOBAL HLOCAL HRSRC HHOOK HDROP HACCEL HPALETTE HRGN")) letter = 'H';
            }
            if (lookup) {
                char kind = 0;
                uint32_t id = 0;
                char code = lookup(user, word, &kind, &id);
                if (code && strchr("viulLqQhHbBnzwpfd", code)) {
                    letter = code;
                    alias = code == 'p' ? kind : 0;
                    *ref = id;
                }
            }
            if (!letter) snprintf(unknown, 128, "%s", word);
            ++named;
        }
    }
    if (ms_integer && named == 1 && unsigneds + signeds <= 1) {
        letter = ms_integer[unsigneds];
        unsigneds = signeds = 0;
    }
    if (named > 1 || (named && (letter == 'd' ? longs > 0 || unsigneds + signeds + shorts + chars + ints : longs + unsigneds + signeds + shorts + chars + ints))) {
        r->error = letter == 'd' ? "long double is not supported" : "a type that is not understood";
        return 0;
    }
    if (!named) {
        if (!(longs + shorts + chars + ints + unsigneds + signeds) || longs > 2 || shorts > 1 || chars > 1 || ints > 1 || unsigneds + signeds > 1 || (chars && longs + shorts + ints) || (longs && shorts)) {
            r->error = "a type is missing";
            return 0;
        }
        letter = chars ? unsigneds ? 'B' : 'b' : shorts ? unsigneds ? 'H' : 'h' : longs == 2 ? unsigneds ? 'Q' : 'q' : longs ? unsigneds ? 'L' : 'l' : unsigneds ? 'u' : 'i';
    }
    while (symbol(r, '*')) {
        char word[128];
        *ref = 0;
        alias = immutable && !is_volatile && letter != 'p' ? (chars && !unsigneds && !signeds ? 'a' : letter == 'w' ? 'w' : 0) : 0;
        letter = 'p';
        unknown[0] = 0;
        for (;;) {
            const char *const before = r->at;
            if (identifier(r, word) && among(word, "const volatile restrict __restrict __restrict__ CONST")) continue;
            r->at = before;
            break;
        }
    }
    if (pointer_kind) *pointer_kind = r->ne || is_volatile ? 0 : alias;
    return letter;
}
static bool skip_brackets(reader *r)
{
    int depth = 1;
    while (depth) {
        if (!*r->at) return false;
        depth += *r->at == '(' ? 1 : *r->at == ')' ? -1 : 0;
        ++r->at;
    }
    return true;
}
static const char *unknown_type(xxdecompiler_prototype *parsed, const char *name)
{
    if (!strcmp(name, "time_t")) return "time_t has target-dependent width. Use __time32_t or __time64_t";
    snprintf(parsed->problem, sizeof(parsed->problem), "the type %.100s is not known", name);
    return parsed->problem;
}
/* A decimal count immediately after a C name is separate from the
 * hexadecimal address optionally following the full declaration. */
static int stdcall_bytes(const char *at, const char **end)
{
    if (*at++ != '@' || !isdigit((unsigned char)*at)) return -1;
    int bytes = 0;
    do {
        bytes = bytes * 10 + (*at++ - '0');
        if (bytes > 8 * XXDECOMPILER_PROTOTYPE_PARAMETERS) return -1;
    } while (isdigit((unsigned char)*at));
    *end = at;
    return bytes % 4 ? -1 : bytes;
}
bool xxdecompiler_prototype_stdcall(const char *decorated, xxdecompiler_prototype *found)
{
    if (!decorated || *decorated != '_' || !found) return false;
    reader r = {decorated + 1, NULL, false};
    char bare[128];
    if (!identifier(&r, bare) || r.at != decorated + 1 + strlen(bare)) return false;
    const char *end;
    const int bytes = stdcall_bytes(r.at, &end);
    if (bytes < 0 || bytes > 4 * XXDECOMPILER_PROTOTYPE_PARAMETERS || *end) return false;
    memset(found, 0, sizeof(*found));
    strcpy(found->name, bare);
    found->result = 'u';
    found->convention = 's';
    memset(found->parameters, 'u', (size_t)bytes / 4);
    return true;
}
static const char *prototype_parse(const char **text, xxdecompiler_prototype *parsed, bool ne,
                                   xxdecompiler_typedef_fn lookup, const void *user)
{
    reader r = {*text, NULL, ne};
    char unknown[128], word[128];
    size_t count = 0;
    memset(parsed, 0, sizeof(*parsed));
    parsed->result = type_read(&r, unknown, parsed, &parsed->result_pointer_kind, lookup, user, &parsed->result_ref);
    if (r.error) return r.error;
    if (unknown[0]) return unknown_type(parsed, unknown);
    while (identifier(&r, word))
        if (!decoration(&r, word, parsed)) {
            snprintf(parsed->name, sizeof(parsed->name), "%s", word);
            break;
        }
    if (r.error) return r.error;
    if (!parsed->name[0]) {
        /* (*)(...), (WINAPI *name)(...). */
        if (!symbol(&r, '(')) return "a function's name is missing";
        while (identifier(&r, word))
            if (!decoration(&r, word, parsed)) return "a * is missing before the name";
        if (r.error) return r.error;
        if (!symbol(&r, '*')) return "a * is missing in a pointer to a function";
        if (identifier(&r, word)) snprintf(parsed->name, sizeof(parsed->name), "%s", word);
        if (!symbol(&r, ')')) return "a ) is missing after the pointer";
        parsed->pointer = true;
    }
    int decorated_bytes = -1;
    if (!parsed->pointer && parsed->name[0] == '_' && parsed->name[1] && *r.at == '@') {
        decorated_bytes = stdcall_bytes(r.at, &r.at);
        if (decorated_bytes < 0 || isdigit((unsigned char)parsed->name[1])) return "invalid __stdcall decoration";
        memmove(parsed->name, parsed->name + 1, strlen(parsed->name));
    }
    if (!symbol(&r, '(')) return "the list of parameters is missing";
    if (!symbol(&r, ')'))
        for (;;) {
            char letter;
            blanks(&r);
            if (!strncmp(r.at, "...", 3)) {
                r.at += 3;
                parsed->variadic = true;
                if (!symbol(&r, ')')) return "a ) is missing after ...";
                break;
            }
            char pointer_kind = 0;
            uint32_t ref = 0;
            letter = type_read(&r, unknown, parsed, &pointer_kind, lookup, user, &ref);
            if (r.error) return r.error;
            if (symbol(&r, '(')) { /* A pointer to a function. */
                if (!skip_brackets(&r) || !symbol(&r, '(') || !skip_brackets(&r)) return "a parameter that is not understood";
                letter = 'p', unknown[0] = 0, pointer_kind = 0, ref = 0;
            } else {
                (void)identifier(&r, word);
                while (symbol(&r, '[')) {
                    while (*r.at && *r.at != ']') ++r.at;
                    if (!symbol(&r, ']')) return "a ] is missing";
                    letter = 'p', unknown[0] = 0, pointer_kind = 0, ref = 0;
                }
            }
            if (unknown[0]) return unknown_type(parsed, unknown);
            if (letter == 'v') {
                if (count || !symbol(&r, ')')) return "a parameter of type void";
                break;
            }
            if (count == XXDECOMPILER_PROTOTYPE_PARAMETERS) return "more than sixteen parameters";
            parsed->parameter_refs[count] = ref;
            parsed->pointer_kinds[count] = pointer_kind;
            parsed->parameters[count++] = letter;
            if (symbol(&r, ',')) continue;
            if (!symbol(&r, ')')) return "a ) is missing after the parameters";
            break;
        }
    while (identifier(&r, word))
        if (!decoration(&r, word, parsed)) return "text after the parameters";
    if (r.error) return r.error;
    if (decorated_bytes >= 0) {
        int bytes = 0;
        for (size_t i = 0; i < count; ++i) bytes += strchr("qQd", parsed->parameters[i]) ? 8 : 4;
        if ((parsed->convention && parsed->convention != 's') || bytes != decorated_bytes) return "declaration disagrees with __stdcall decoration";
        parsed->convention = 's';
    }
    if (symbol(&r, '@')) {
        char *end;
        unsigned long long address;
        blanks(&r);
        if (!isxdigit((unsigned char)*r.at)) return "an address is missing after @";
        errno = 0;
        address = strtoull(r.at, &end, 16);
        if (errno == ERANGE || address > UINT64_MAX) return "the address is too large";
        r.at = end;
        parsed->address = (uint64_t)address;
        parsed->has_address = true;
    }
    if (parsed->pointer && !parsed->has_address) return "the address of the call is missing: (*)(...)@ADDRESS";
    if (parsed->format && (!parsed->variadic || !parsed->format_parameter || parsed->format_parameter > count || parsed->parameters[parsed->format_parameter - 1] != 'p'))
        return "a format attribute that names no text parameter";
    /* printf by its own name reads its arguments as printf does. */
    if (parsed->variadic && !parsed->pointer && !parsed->format)
        for (unsigned set = 0; set < 2 && !parsed->format; ++set) {
            xxdecompiler_prototype known;
            if (!xxdecompiler_prototype_find((xxdecompiler_prototype_set)set, parsed->name, &known) || !known.variadic || strlen(known.parameters) != count || known.format_parameter > count ||
                !known.format || (known.format != XXDECOMPILER_FORMAT_OPEN && parsed->parameters[known.format_parameter - 1] != 'p'))
                continue;
            parsed->format = known.format;
            parsed->format_wide = known.format_wide;
            parsed->format_parameter = known.format_parameter;
        }
    if (parsed->variadic && parsed->convention == 's') return "a __stdcall function takes no variable arguments";
    blanks(&r);
    if (*r.at && *r.at != ';') return "text after the declaration";
    while (*r.at == ';' || *r.at == ' ' || *r.at == '\t' || *r.at == '\r' || *r.at == '\n') ++r.at;
    *text = r.at;
    return NULL;
}
const char *xxdecompiler_prototype_parse(const char **text, xxdecompiler_prototype *parsed)
{
    return prototype_parse(text, parsed, false, NULL, NULL);
}
static bool prototype_next(const char **text, xxdecompiler_prototype *parsed, const char **problem, bool ne,
                           xxdecompiler_typedef_fn lookup, const void *user)
{
    const char *at = *text;
    *problem = NULL;
    while (at && *at) {
        char line[1024];
        const size_t whole = strcspn(at, "\n;");
        size_t size = 0;
        const char *from = line;
        while (size < whole && at[size] != '#' && !(at[size] == '/' && at[size + 1] == '/')) ++size;
        /* A comment goes to the end of its line. */
        *text = size < whole ? at + strcspn(at, "\n") : at + whole;
        if (**text) ++*text;
        while (size && isspace((unsigned char)*at)) ++at, --size;
        while (size && isspace((unsigned char)at[size - 1])) --size;
        if (size) {
            if (size >= sizeof(line)) {
                memset(parsed, 0, sizeof(*parsed));
                *problem = "a declaration longer than 1023 characters";
            } else {
                memcpy(line, at, size);
                line[size] = 0;
                *problem = prototype_parse(&from, parsed, ne, lookup, user);
            }
            /* The parser already formats unknown types in parsed->problem. */
            if (*problem && *problem != parsed->problem)
                snprintf(parsed->problem, sizeof(parsed->problem), "%s", *problem);
            return !*problem;
        }
        at = *text;
    }
    return false;
}
bool xxdecompiler_prototype_next(const char **text, xxdecompiler_prototype *parsed, const char **problem)
{
    return prototype_next(text, parsed, problem, false, NULL, NULL);
}
bool xxdecompiler_prototype_next_typed(const char **text, xxdecompiler_prototype *parsed, const char **problem,
                                        xxdecompiler_typedef_fn lookup, const void *user)
{
    return prototype_next(text, parsed, problem, false, lookup, user);
}
bool xxdecompiler_prototype_next_ne(const char **text, xxdecompiler_prototype *parsed, const char **problem)
{
    return prototype_next(text, parsed, problem, true, NULL, NULL);
}
void xxdecompiler_prototype_target_of(const xxdecompiler_source_function *f, xxdecompiler_prototype_target *target)
{
    memset(target, 0, sizeof(*target));
    target->family = f->family;
    target->mode = f->mode;
    target->abi = f->abi;
    target->windows = f->system == XXDECOMPILER_SOURCE_SYSTEM_WINDOWS || f->abi == XXDECOMPILER_SOURCE_ABI_X64_WINDOWS || f->abi == XXDECOMPILER_SOURCE_ABI_X86_MSVC;
    target->apple = f->system == XXDECOMPILER_SOURCE_SYSTEM_DARWIN;
}

void xxdecompiler_prototype_attach_types(const xxdecompiler_prototype *p, const struct xxdecompiler_type_graph *graph,
                                         xxdecompiler_source_parameter *parameters, xxdecompiler_source_callee *callee)
{
    if (!graph || !p || p->types != graph || !callee || callee->parameter_count != strlen(p->parameters)) return;
    if (p->result_ref && p->result != 'v') {
        memset(&callee->return_type, 0, sizeof(callee->return_type));
        callee->return_type.type_ref = p->result_ref;
    }
    for (size_t i = 0; parameters && i < callee->parameter_count && i < XXDECOMPILER_PROTOTYPE_PARAMETERS; ++i) {
        if (!p->parameter_refs[i]) continue;
        memset(&parameters[i].type, 0, sizeof(parameters[i].type));
        parameters[i].type.type_ref = p->parameter_refs[i];
    }
}
