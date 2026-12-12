/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_SOURCE_H
#define XDC_PYTHON_SOURCE_H
#include "xxdecompiler_python_norm.h"
typedef enum py_expr_kind
{
    PE_CONST,
    PE_NAME,
    PE_ATTR,
    PE_SUB,
    PE_SLICE,
    PE_UNARY,
    PE_BINARY,
    PE_COMPARE,
    PE_CALL,
    PE_TUPLE,
    PE_LIST,
    PE_SET,
    PE_DICT,
    PE_STAR,
    PE_DSTAR,
    PE_FORMAT,
    PE_STRING,
    PE_FUNCTION,
    PE_CLASS,
    PE_BUILD_CLASS,
    PE_NULL,
    PE_IMPORT,
    PE_IMPORT_FROM,
    PE_UNPACK,
    PE_ASSERT_ERROR,
    PE_CHAIN,
    PE_CLOSURE,
    PE_BOOL,
    PE_CONDITIONAL,
    PE_WALRUS,
    PE_ITERATOR,
    PE_COMPARE_CHAIN,
    PE_YIELD,
    PE_YIELD_FROM,
    PE_AWAIT,
    PE_GEN_INPUT,
    PE_GENEXPR,
    PE_GEN_FOR,
    PE_GEN_IF,
    PE_COMPREHENSION,
    PE_PATTERN,
    PE_TYPE_PARAM,
    PE_TYPE_ALIAS,
    PE_GENERIC_BASE,
    PE_TYPE_DEFAULT,
    PE_CLASSDICT, PE_SMALL_INT,
    PE_TEMPLATE,
    PE_INTERPOLATION,
    PE_ANNOTATION,
    PE_FOLDED314,
    /* Operand text already rendered by the release-local 2.7 adapter; printed
     * verbatim, and only inside a 2.7 code view. */
    PE_RENDERED,
    /* K91: a new string, bytes or float literal operand of a folded 3.14 operation (text is the
     * rendered literal); it is no pool constant. */
    PE_K91_LITERAL
} py_expr_kind;
typedef struct py_comp_clause py_comp_clause;
typedef struct py_expr py_expr;
struct py_comp_clause
{
    py_expr *target, *value;
    py_comp_clause *next;
    bool filter;
    bool asynchronous;
    /* 3.6 filter tests: 1 = value-level not that still needs an and-join,
     * 2 = plain positive test (a possible join partner). */
    uint8_t legacy_join;
    /* K33: rejection edge provenance of a filter and its proven line layout. */
    uint32_t branch;
    bool plain_edge, latch_edge, line_break;
};
struct py_expr
{
    py_expr_kind kind;
    uint32_t identity, effect, flags, arg;
    uint32_t first_op;
    uint32_t creation_op;
    bool layout_break; /* Proven 3.14 local-load line boundary. */
    xxbyte_python_object object;
    const char *text;
    py_expr *a, *b, *c, **items;
    size_t count, code, capacity;
    py_comp_clause *clauses;
    py_expr *type_params;
    py_expr *deferred_annotations;
    size_t type_scope;
    /* K33: NOP runs a def statement claimed in front of its folded default and annotation tuples. */
    uint16_t layout_defaults, layout_annotations;
};
typedef enum py_stmt_kind
{
    PS_EXPR,
    PS_ASSIGN,
    PS_DELETE,
    PS_RETURN,
    PS_RAISE,
    PS_ASSERT,
    PS_DEF,
    PS_IMPORT,
    PS_PASS,
    PS_ANNOTATE,
    PS_IF,
    PS_WHILE,
    PS_FOR,
    PS_BREAK,
    PS_CONTINUE,
    PS_TRY,
    PS_MATCH,
    PS_CASE,
    PS_TYPE_ALIAS,
    PS_WITH,
    PS_FINALLY
} py_stmt_kind;
typedef struct py_handler
{
    py_expr *type, *name;
    struct py_stmt *body;
    struct py_handler *next;
} py_handler;
typedef struct py_stmt
{
    py_stmt_kind kind;
    py_expr *a, *b, *c;
    uint32_t identity, flags;
    struct py_stmt *next;
    struct py_stmt *body, *orelse;
    struct py_stmt *finalbody;
    py_handler *handlers;
} py_stmt;
typedef struct py314_state
{
    xxbyte_python_position *positions;
    size_t position_count;
    struct py314_module_annotations *module_annotations;
    struct py314_fold_plan *folded;
    bool layout_lines;
    bool decision_loop; /* K60: admitted top-loop decision, active only during its reducer. */
    bool layout_reads; /* Bounded second plan for printed conditional values. */
    bool function_signature; /* Proven deferred dictionary emitted in its owner signature. */
    size_t detached_signature_function, detached_signature_annotation; /* Reciprocal 1-based sibling attachment. */
    struct py314_value_join *value_joins;
    size_t value_join_count;
    struct py_k68_handler_exit_record *k68_handler_exits;
    struct py_k91_break *k91_breaks; /* K91: comprehension targets printed on a clause line of their own. */
    bool k94_store_lines; /* K94: store/load line plan tried. */
    bool k94_gen_lines; /* K94: generator expression clauses printed on lines of their own. */
    unsigned k94_machinery; /* K94: try cuts walked past unprinted operations in these line groups. */
    uint32_t k94_groups[4];
    struct k98_pool *k98_pool; /* K98: value index of the constant pool */
} py314_state;
typedef struct py_code
{
    xxbyte_python_code_view view;
    xxbyte_python_object *locals;
    const uint8_t *kinds;
    const char *qualname;
    xxbyte_python_object static_attributes;
    xxbyte_python_object class_qual_constant, class_line_constant;
    uint32_t *block_at, *block_first;
    int32_t *input_depths; /* R4: original validated depths, shared by private views. */
    uint8_t *loops, *dominators, *postdominators;
    size_t block_count;
    uint32_t region_exit;
    uint32_t creation_count;
    py_norm norm;
    py_exception *exceptions;
    size_t exception_count;
    uint8_t *exc_skip, *exception_claimed;
    size_t expression_base;
    bool values_disabled; /* Preserve the established recovery before an extension. */
    bool value_graph; /* Private view of a proven conditional-value graph. */
    struct py_pool_index *pool_index;
    struct py_try_region *tries;
    struct py_star_region *stars;
    struct py_cleanup_region *cleanups;
    uint32_t deferred_first, deferred_end;
    uint32_t *owners;
    struct py_edge_annotation *edges;
    /* K33: per instruction, 1 = header-layout NOP recorded, 2 = claimed by a def statement. */
    uint8_t *layout_nops;
    py_stmt *first, *last;
    py_stmt *parallel_assignment;
    size_t parallel_next;
    py_expr *return_value;
    py_expr *dead_locals;
    uint8_t *table_seeds;
    uint8_t *table_references;
    bool table_reference_region, table_reference_backedge;
    uint8_t table_legacy;
    bool table_gain;
    uint32_t table_failure, table_expected, table_actual;
    size_t table_preflight_available, table_preflight_cap;
    py_expr *gen_clauses, *gen_value;
    xxbyte_python_object gen_dead_constant;
    uint32_t gen_dead_at;
    uint32_t suspension_level;
    xxdecompiler_unit_code_result *result;
    uint8_t state, published, detached;
    /* Recovered, but its body declined while printing: it stays a fallback
     * and its implicit children need independent creation expressions. */
    bool print_declined;
    /* Nonzero while print_code_body prints this recovered body (proof.c). */
    uint8_t body_printing;
    size_t parent;
    py314_state *release314; /* Arena state keeps recursive code views small. */
    uint8_t *late_constants;
    uint32_t *small_constants;
    uint32_t class_dict_slot;
    size_t annotation_owner; /* 1-based owning function for a proven 3.14 annotation protocol. */
    size_t class_annotate; /* 1-based 3.14 class __annotate__ code recovered into this class body. */
    uint8_t *fast_calls; /* 3.14: per operation, 1 at the slow CALL of a proven all/any/tuple fast path. */
    size_t detached_first, detached_next;
    bool class_body, seen_return, annotations, constant_loop, genexpr, gen_dead_final;
    bool type_scope, type_class, type_class_ready;
    bool detached_binding_rewrite, dict_scope_pending;
    bool creation_context;
    bool damaged_refused, proof_refused;
    py_expr *creation_expression;
    uint8_t *creation_imports;
    uint8_t creation_history;
    bool gen_filter_lines;
    py_expr **type_locals;
    py_expr *type_parameters;
    const char *legacy_qualname;
} py_code;
typedef enum py_edge_kind
{
    PY_EDGE_NONE, PY_EDGE_LATCH, PY_EDGE_CONTINUE, PY_EDGE_BREAK, PY_EDGE_THREADED, PY_EDGE_CLONED_EXIT
} py_edge_kind;
typedef struct py_edge_annotation
{
    py_edge_kind kind;
    uint32_t target, source_identity;
} py_edge_annotation;
/* K42: code objects whose implicit exit copies were redirected (clones.c). */
typedef struct py_k42_clone
{
    const py_op *ops;
    const uint8_t *implicit;
} py_k42_clone;
typedef struct py_source
{
    const void *context;
    py_k42_clone *k42_clones;
    size_t k42_clone_count;
    const py_op **k95_copies; /* K95: 3.10/3.11 code objects whose None exits are all implicit copies */
    size_t k95_copy_count;
    const xxbyte_python_file *file;
    xdc_arena arena;
    py_code *codes;
    /* K40: per code object, its 3.6 scalar constant-folding history or NULL; NULL without any. */
    struct py_fold36 **fold36;
    /* K47: open-span proofs of code objects owning exception entries, or NULL. */
    struct py_open_spans *open_spans;
    struct py_legacy_creation *legacy_creation; /* K57: proven opaque-parent lexical cells. */
    bool k58_flags_checked, k58_flags_valid;
    bool k91_folds; /* K91: py_scope_order may respell late 3.14 constants (final order retry only). */
    struct py_table_region *table_regions; /* Arena-owned exception proof provenance. */
    uint8_t *k79_marks; /* K79: per code object, 1 = recovered through a K79 admission (arena-owned, lazily made). */
    size_t table_proof_serial;
    struct py_static_attributes *static_attributes; /* Active class print proof, arena-owned. */
    size_t count, work, print_work;
    uint32_t next_value;
    uint8_t *printed;
    size_t printed_count;
    uint32_t *print_log;
    size_t print_used, print_capacity;
    size_t root;
    size_t current_code;
    unsigned detached_depth;
    /* The recovered module root failed to print: its implicit children need
     * independent creation expressions for the detached module. */
    bool creation_retry;
    unsigned legacy_fdepth;
    bool legacy_fexpr;
    bool legacy_future_checked, legacy_future_valid;
    bool annotation_protocol_invalid;
    bool root_printing;
    uint32_t root_import_end;
    const xdc_writer *line_writer;
    size_t counted_bytes, counted_lines;
    struct py_frozen62 *frozen62;
    struct py_f1_lines *f1_lines; /* F1: the last decoded line table (one code object, arena-owned), or NULL. */
    xxdecompiler_unit_result *result;
    const xxdecompiler_unit_options *options;
} py_source;
typedef struct py_loop py_loop;
typedef struct py_try_region py_try_region;
bool py_exception_prepare(py_source *, py_code *);
bool py_star_prepare(py_source *, py_code *);
bool py_star_dispatch(const py_code *, uint32_t);
int py_star_region(py_source *, py_code *, size_t, uint32_t, uint32_t, py_loop *, unsigned, uint32_t *);
bool py_star_orphan(const py_code *, uint32_t, uint32_t);
int py_tail_condition(py_source *, py_code *, size_t, uint32_t, uint32_t *, uint32_t *, uint32_t, py_expr **, py_loop *, unsigned);
int py_tail_return(py_source *, py_code *, size_t, uint32_t, uint32_t, uint32_t, py_expr *, unsigned);
bool py_tail_fallthrough(py_source *, const py_stmt *, unsigned);
bool py_cleanup_prepare(py_source *, py_code *);
bool py_cleanup_finish(py_source *, const py_code *);
bool py_cleanup_target(const py_code *, uint32_t);
bool py_cleanup_continuation(const py_code *, uint32_t);
bool py_cleanup_out_of_line(const py_code *, uint32_t, uint32_t);
bool py_cleanup_spans(const py_code *, uint32_t, uint32_t);
bool py_cleanup_cloned_exit(py_source *, const py_code *, uint32_t, uint32_t);
bool py_cleanup_branch_tail(const py_code *, uint32_t, uint32_t, uint32_t *);
int py_cleanup_region(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr **, size_t *, py_loop *, unsigned, uint32_t *);
bool py_exception_preflight(const py_norm *, xxdecompiler_unit_code_result *);
void py_exception_returns(py_source *, py_code *);
int py_exception_region(py_source *, py_code *, size_t, uint32_t, uint32_t, py_loop *, unsigned, uint32_t *);
bool py_exception_loop_latch(py_code *, py_loop *, uint32_t);
bool py_exception_loop_exit(const py_code *, const py_loop *, uint32_t);
bool py_recover_range(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr **, size_t *, py_loop *, unsigned);
bool py_comprehension_name(const char *);
py_expr *py_comprehension_child(py_source *, py_expr *, py_expr *, unsigned);
bool py_comprehension_inline(py_source *, py_code *, size_t, uint32_t, py_expr *, size_t, py_expr **, uint32_t *, unsigned);
bool py_legacy_class_qualname(py_source *, py_code *, const char *);
bool py_print_comprehension(py_source *, xdc_writer *, py_expr *, unsigned);
py_expr *py_new_expr(py_source *, py_expr_kind);
py_expr **py_items(py_source *, size_t);
py_expr *py_constant(py_source *, xxbyte_python_object);
py_expr *py_name(py_source *, const py_code *, xxbyte_python_code_field, uint32_t);
py_expr *py_fold_call(py_source *, py_code *, const py_op *, py_expr **, size_t *, py_expr **);
const char *py_text(py_source *, xxbyte_python_object, bool);
bool py_identifier(const char *);
bool py_shape_extend(py_source *, py_expr *, py_expr **, size_t);
int py_shape_parallel_start(py_source *, py_code *, py_expr **, size_t);
bool py_shape_parallel_store(py_source *, py_code *, py_expr *, py_expr *, size_t);
int py_shape_fast_parallel(py_source *, py_code *, uint32_t, uint32_t, py_expr **);
bool py_shape_assert_history(py_source *, py_code *);
bool py_shape_parallel_candidate(const py_code *, uint32_t, uint32_t);
bool py_shape_raised_exit(py_source *, const py_stmt *);
bool py_shape_for_terminal(py_source *, const py_code *, uint32_t);
bool py_shape_empty_continue(const py_code *, uint32_t, const py_loop *);
bool py_shape_loop_join(py_source *, const py_code *, uint32_t, uint32_t, uint32_t, const py_loop *);
bool py_shape_local_call(py_source *, const py_code *, py_expr *);
bool py_shape_except_return(py_source *, const py_code *, const py_try_region *, uint32_t);
bool py_shape_qualnames(py_source *);
bool py_shape_pool(py_source *, py_code *, size_t, bool, bool);
int py_shape_constant_slot(py_source *, py_code *, xxbyte_python_object, uint32_t *);
py_expr *py_shape_assert(py_source *, const py_op *, py_expr *);
bool py_recover(py_source *, size_t, bool, unsigned);
bool py_source_edge_proof(py_source *, py_code *);
bool py_print_expr(py_source *, xdc_writer *, py_expr *, unsigned);
bool py_print_code(py_source *, xdc_writer *, size_t, unsigned);
/* Structured body only; no fallback stub. Used by detached definitions. */
bool py_print_body(py_source *, xdc_writer *, size_t, unsigned);
/* Detached definitions: a structured child printed inside a fallback body. */
bool py_detached_parents(py_source *);
bool py_detached_printable(py_source *, size_t);
bool py_detached_alone(py_source *, size_t);
bool py_detached_context(py_source *, py_code *);
bool py_detached_prelude(py_source *, xdc_writer *, size_t);
bool py_print_detached(py_source *, xdc_writer *, size_t, unsigned);
bool py_print_detached_scope(py_source *, xdc_writer *, size_t, unsigned);
bool py_print_detached_module(py_source *, xdc_writer *);
/* Prove the parent's printed creation site and retain lexical context for a
 * selection. known remains true on a failed real-site print, so callers do
 * not mislabel it as a definition whose parent fell back. */
bool py_print_selection(py_source *, xdc_writer *, size_t, bool *known);
bool py_print_code_fallback(py_source *, xdc_writer *, size_t);
/* Decompile one code object as structured source or a marked fallback. */
bool py_source_code(const void *, const xxdecompiler_unit_options *, size_t, xxdecompiler_unit_result *, xdc_writer *);
bool py_scope_order(py_source *, py_code *);
bool py_history_order(py_source *, py_code *);
bool py_history_constant(py_source *, const py_code *, uint32_t, uint32_t);
py_expr *py_branch_condition(py_source *, const py_op *, py_expr *);
bool py_exit_equivalent(py_source *, const py_code *, uint32_t, uint32_t);
uint32_t py_loop_history_exit(py_source *, py_code *, uint32_t, uint32_t, uint32_t, uint32_t);
int py_loop_history(py_source *, py_code *, size_t, uint32_t, uint32_t, uint32_t, uint32_t,
    py_expr *, py_loop *, unsigned, uint32_t *);
int py_cleanup_graph_prepare(py_source *, py_code *, uint32_t);
bool py_cleanup_graph_register(py_source *, py_code *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
bool py_cleanup_graph_trim(py_source *, py_code *, py_stmt **, unsigned, bool);
bool py_scope_global_shadow(py_source *, const py_code *, uint32_t, bool *);
bool py_gen_prepare(py_source *, py_code *, xxbyte_python_code_view *);
bool py_gen_unreachable(const py_norm *, uint32_t, uint32_t);
bool py_genexpr_recover(py_source *, py_code *);
bool py_legacy_assert_prepare(py_source *, py_code *);
bool py_legacy_assert_finish(py_source *, py_code *);
bool py_legacy_comp_input(py_source *, const py_code *);
bool py_legacy_detached_placeholder(py_source *, xdc_writer *, size_t);
bool py_legacy_finish(py_source *, py_code *);
bool py_legacy_detached_safe(py_source *, py_code *);
py_expr *py_gen_call(py_source *, const py_code *, py_expr *);
bool py_gen_print(py_source *, xdc_writer *, py_expr *, unsigned);
bool py_print_mark(py_source *, uint32_t);
void py_print_abort(py_source *, size_t, size_t);
bool py_print_fallback(py_source *, xdc_writer *, size_t, bool);
void py_disassemble(xdc_writer *, const xxbyte_python_file *, const xxbyte_python_code_view *, size_t *);
/* Source-only dense legacy comments preserve parent optimizer state. */
void py_disassemble_source(xdc_writer *, const xxbyte_python_file *, const xxbyte_python_code_view *, size_t *);
bool py_print_def(py_source *, xdc_writer *, const char *, py_expr *, unsigned);
bool py_print_literal(py_source *, xdc_writer *, xxbyte_python_object, unsigned);
bool py_print_parameters(py_source *, xdc_writer *, py_expr *, bool, unsigned);
bool py_source_module(const void *, const xxdecompiler_unit_options *, xxdecompiler_unit_result *, xdc_writer *);
/* Private protocol hooks. A positive dispatch result consumes instructions;
 * zero leaves the ordinary recovery unchanged; negative refuses this body. */
int py_match_recover(py_source *, py_code *, size_t, uint32_t *, uint32_t, py_expr **, size_t *, void *, unsigned);
bool py_match_print(py_source *, xdc_writer *, py_code *, py_stmt *, unsigned);
bool py_pattern_print(py_source *, xdc_writer *, py_expr *, unsigned);
py_stmt *py_add_stmt(py_source *, py_code *, py_stmt_kind, py_expr *, py_expr *);
py_code *py_part_code(py_source *, const py_code *);
bool py_recover_fragment(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr **, size_t *, void *, unsigned);
bool py_print_suite(py_source *, xdc_writer *, py_code *, py_stmt *, unsigned);
int py_types_op(py_source *, py_code *, size_t, uint32_t *, py_expr **, size_t *, unsigned);
bool py_types_call(py_source *, py_code *, py_expr **, unsigned);
bool py_types_init(py_source *, py_code *);
bool py_types_finish(py_source *, py_code *);
bool py_type_parameters_print(py_source *, xdc_writer *, py_expr *, unsigned);
bool py_type_alias_print(py_source *, xdc_writer *, py_expr *, unsigned);
bool py_type_expression_print(py_source *, xdc_writer *, py_expr *, unsigned);
/* Private Python 2.7 entry points; the printing contract is xxdecompiler_python_py27_print.h. */
bool py27_source_module(const void *, const xxdecompiler_unit_options *, xxdecompiler_unit_result *, xdc_writer *);
bool py27_source_selection(const void *, const xxdecompiler_unit_options *, size_t, xxdecompiler_unit_result *, xdc_writer *);
#endif
