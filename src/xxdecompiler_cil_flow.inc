/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT
 *
 * Structured CIL rendering. This operates on validated basic blocks, typed
 * expression definitions, and explicit edge-copy records, never source labels.
 * A bounded dominance/postdominance analysis identifies single-entry natural
 * loops and diamond regions. The complete candidate is rendered in a scratch
 * buffer; any unsupported graph retains the original, fully validated CFG.
 */
typedef struct cil_flow_loop {
    unsigned char *members;
    size_t header, exit, latch, latches;
} cil_flow_loop;
typedef struct cil_flow {
    cil_context *c;
    size_t n, words, work;
    uint64_t *dom, *post;
    unsigned char *visited;
    cil_flow_loop *loops;
    size_t *join;
    xdc_buffer *out;
    unsigned recursion;
} cil_flow;
typedef struct cil_flow_scope {
    const cil_flow_loop *loop;
    size_t continuation, update_block, update_start, test_block, test_start;
} cil_flow_scope;
#define CIL_FLOW_WORK_LIMIT 16000000u
static bool cil_flow_step(cil_flow *f)
{
    return ++f->work <= CIL_FLOW_WORK_LIMIT;
}

static bool cil_flow_bit(const uint64_t *bits, size_t bit)
{
    return (bits[bit / 64] & (UINT64_C(1) << (bit % 64))) != 0;
}
static void cil_flow_set(uint64_t *bits, size_t bit)
{
    bits[bit / 64] |= UINT64_C(1) << (bit % 64);
}
static size_t cil_flow_popcount(const uint64_t *bits, size_t words)
{
    size_t count = 0, i;
    for (i = 0; i < words; ++i) {
        uint64_t value = bits[i];
        while (value) { value &= value - 1; ++count; }
    }
    return count;
}
static bool cil_flow_has_edge(const cil_flow *f, size_t from, size_t to)
{
    size_t i;
    const cil_block *b;
    if (from == f->n || !f->c->blocks[from].reached) return false;
    b = f->c->blocks + from;
    if (!b->edge_count) return to == f->n;
    for (i = 0; i < b->edge_count; ++i) if (b->edges[i].target == to) return true;
    return false;
}
static bool cil_flow_dominance(cil_flow *f, uint64_t *matrix, bool reverse)
{
    size_t i, j, word, iteration;
    uint64_t *all = (uint64_t *)calloc(f->words, sizeof(*all));
    uint64_t *next = (uint64_t *)malloc(f->words * sizeof(*next));
    bool result = false;
    if (!all || !next) goto done;
    for (i = 0; i <= f->n; ++i) if (i == f->n || f->c->blocks[i].reached) cil_flow_set(all, i);
    for (i = 0; i <= f->n; ++i) {
        uint64_t *row = matrix + i * f->words;
        if (i == (reverse ? f->n : 0)) cil_flow_set(row, i);
        else memcpy(row, all, f->words * sizeof(*row));
    }
    for (iteration = 0; iteration <= f->n; ++iteration) {
        bool changed = false;
        for (i = 0; i <= f->n; ++i) {
            uint64_t *row = matrix + i * f->words;
            bool predecessor = false;
            if (i == (reverse ? f->n : 0) || (i < f->n && !f->c->blocks[i].reached)) continue;
            memcpy(next, all, f->words * sizeof(*next));
            for (j = 0; j <= f->n; ++j) {
                const uint64_t *other;
                if (!cil_flow_step(f)) goto done;
                if (!(reverse ? cil_flow_has_edge(f, i, j) : cil_flow_has_edge(f, j, i))) continue;
                predecessor = true;
                other = matrix + j * f->words;
                for (word = 0; word < f->words; ++word) next[word] &= other[word];
            }
            if (!predecessor) goto done;
            cil_flow_set(next, i);
            if (memcmp(row, next, f->words * sizeof(*row))) {
                memcpy(row, next, f->words * sizeof(*row));
                changed = true;
            }
        }
        if (!changed) { result = true; break; }
    }
done:
    free(all);
    free(next);
    return result;
}
static bool cil_flow_analyze(cil_flow *f)
{
    size_t i, j, k;
    unsigned char *can_exit = (unsigned char *)calloc(f->n + 1, 1);
    size_t *queue = (size_t *)malloc(f->n * sizeof(*queue));
    if (!can_exit || !queue) { free(can_exit); free(queue); return false; }
    can_exit[f->n] = 1;
    for (i = 0; i <= f->n; ++i) {
        bool changed = false;
        for (j = 0; j < f->n; ++j) if (f->c->blocks[j].reached && !can_exit[j]) {
            for (k = 0; k <= f->n; ++k) {
                if (!cil_flow_step(f)) { free(can_exit); free(queue); return false; }
                if (can_exit[k] && cil_flow_has_edge(f, j, k)) {
                    can_exit[j] = 1;
                    changed = true;
                    break;
                }
            }
        }
        if (!changed) break;
    }
    for (i = 0; i < f->n; ++i) if (f->c->blocks[i].reached && !can_exit[i]) { free(can_exit); free(queue); return false; }
    free(can_exit);
    if (!cil_flow_dominance(f, f->dom, false) || !cil_flow_dominance(f, f->post, true)) { free(queue); return false; }
    for (i = 0; i < f->n; ++i) {
        const cil_block *b = f->c->blocks + i;
        size_t best = 0;
        f->join[i] = f->n;
        if (!b->reached) continue;
        for (j = 0; j <= f->n; ++j) if (j != i && cil_flow_bit(f->post + i * f->words, j)) {
            size_t rank = cil_flow_popcount(f->post + j * f->words, f->words);
            if (rank > best) { f->join[i] = j; best = rank; }
        }
        for (j = 0; j < b->edge_count; ++j) {
            size_t header = b->edges[j].target, read = 0, queued = 0;
            cil_flow_loop *loop;
            if (!cil_flow_bit(f->dom + i * f->words, header)) continue;
            loop = f->loops + header;
            if (!loop->members) {
                loop->members = (unsigned char *)calloc(f->n, 1);
                if (!loop->members) { free(queue); return false; }
                loop->header = header;
                loop->exit = SIZE_MAX;
                loop->latch = i;
            }
            ++loop->latches;
            loop->members[header] = 1;
            if (!loop->members[i]) { loop->members[i] = 1; queue[queued++] = i; }
            while (read < queued) {
                size_t node = queue[read++];
                for (k = 0; k < f->n; ++k) {
                    if (!cil_flow_step(f)) { free(queue); return false; }
                    if (!loop->members[k] && cil_flow_has_edge(f, k, node)) {
                        loop->members[k] = 1;
                        queue[queued++] = k;
                    }
                }
            }
        }
    }
    free(queue);
    for (i = 0; i < f->n; ++i) if (f->loops[i].members) {
        cil_flow_loop *loop = f->loops + i;
        for (j = 0; j < f->n; ++j) if (loop->members[j]) {
            const cil_block *b = f->c->blocks + j;
            for (k = 0; k < b->edge_count; ++k) if (!loop->members[b->edges[k].target]) {
                if (loop->exit == SIZE_MAX) loop->exit = b->edges[k].target;
                else if (loop->exit != b->edges[k].target) return false;
            }
            if (j != i) for (k = 0; k < f->n; ++k) {
                if (!cil_flow_step(f)) return false;
                if (!loop->members[k] && cil_flow_has_edge(f, k, j)) return false;
            }
        }
        if (loop->exit == SIZE_MAX) return false;
    }
    /* A non-dominating cyclic entry is irreducible; visited-node checking in
     * the renderer also rejects it without leaking a partial candidate. */
    return true;
}

static void cil_flow_indent(xdc_buffer *out, unsigned indent)
{
    unsigned i;
    for (i = 0; i < indent; ++i) xdc_append(out, "    ");
}
static bool cil_flow_span(cil_flow *f, const cil_block *block, size_t start, size_t end, unsigned indent)
{
    const char *source = block->body.data;
    if (end < start || end > block->body.size) return false;
    while (start < end) {
        size_t line = start, spaces = 0;
        while (start < end && source[start] != '\n') ++start;
        while (line < start && source[line] == ' ' && spaces < 4) { ++line; ++spaces; }
        cil_flow_indent(f->out, indent);
        xdc_append_n(f->out, source + line, start - line);
        xdc_append(f->out, "\n");
        if (start < end) ++start;
    }
    return !f->out->status;
}
/* Only expression definitions whose execution order is preserved by C#'s
 * left-to-right operands may be folded. Calls, fields, checked arithmetic,
 * floating-point rounding, dup and writes remain materialized. Array length
 * stays in the condition at the same execution point, including its null
 * exception. This whitelist describes IL operations, not emitted text. */
static bool cil_flow_foldable(uint32_t op)
{
    return op == 0x00 || (op >= 0x02 && op <= 0x09) || op == 0x0e || op == 0x11 || op == 0xfe09 || op == 0xfe0c ||
           op == 0x14 || (op >= 0x15 && op <= 0x21) || (op >= 0x58 && op <= 0x5a) || (op >= 0x5f && op <= 0x66) ||
           (op >= 0x67 && op <= 0x6a) || op == 0x6d || op == 0x6e || op == 0x8e || op == 0xd1 || op == 0xd2 || op == 0xd3 ||
           (op >= 0xfe01 && op <= 0xfe05);
}
static bool cil_flow_identifier_char(unsigned char ch)
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
}
/* Render the recorded typed expression DAG. A temporary is substituted only
 * by a validated definition within this exact pure instruction suffix. */
static bool cil_flow_expression(cil_flow *f, xdc_buffer *out, const cil_block *b, size_t first, size_t last,
                                size_t start, size_t end, unsigned nesting)
{
    const char *source = b->body.data;
    if (nesting > 64 || end < start || end > b->body.size) return false;
    while (start < end) {
        size_t token = start;
        if (!cil_flow_step(f)) return false;
        if (!cil_flow_identifier_char((unsigned char)source[start])) { xdc_append_n(out, source + start++, 1); continue; }
        while (start < end && cil_flow_identifier_char((unsigned char)source[start])) ++start;
        if (start - token > 7 && !memcmp(source + token, "__xdc_t", 7)) {
            size_t i, index = 0;
            bool number = true;
            for (i = token + 7; i < start; ++i) {
                if (source[i] < '0' || source[i] > '9' || index > f->c->instruction_count / 10 + 1) { number = false; break; }
                index = index * 10 + (unsigned)(source[i] - '0');
            }
            if (number) {
                const cil_ins *definition;
                if (index < first || index >= last) return false;
                definition = f->c->instructions + index;
                if (!definition->expression_end || definition->block != (size_t)(b - f->c->blocks)) return false;
                xdc_append(out, "(");
                if (!cil_flow_expression(f, out, b, first, index, definition->expression_start, definition->expression_end, nesting + 1)) return false;
                xdc_append(out, ")");
                continue;
            }
        }
        xdc_append_n(out, source + token, start - token);
        if (out->status) return false;
    }
    return !out->status;
}
static bool cil_flow_condition(cil_flow *f, size_t node, xdc_buffer *condition, size_t *first, size_t *prefix_end)
{
    const cil_block *b = f->c->blocks + node;
    size_t cursor = b->end - 1, candidate = SIZE_MAX;
    if (b->edge_count != 2 || !b->condition_end) return false;
    if (f->c->compact) {
        xdc_append_n(condition, b->body.data + b->condition_start, b->condition_end - b->condition_start);
        *first = b->source_end == b->source_start ? b->first : b->end - 1;
        *prefix_end = b->source_end;
        return !condition->status;
    }
    while (cursor > b->first) {
        const cil_ins *ins = f->c->instructions + cursor - 1;
        if (!cil_flow_foldable(ins->decoded.opcode)) break;
        if (cil_floating(ins->expression_kind) && ins->decoded.opcode >= 0x58 && ins->decoded.opcode <= 0x66) break;
        --cursor;
        if (!ins->stack_before) candidate = cursor;
    }
    if (candidate == SIZE_MAX) return false;
    if (!cil_flow_expression(f, condition, b, candidate, b->end - 1, b->condition_start, b->condition_end, 0)) return false;
    *first = candidate;
    *prefix_end = f->c->instructions[candidate].source_start;
    return true;
}
static void cil_flow_condition_text(cil_flow *f, const cil_block *b, const xdc_buffer *condition, bool negate)
{
    if (negate) xdc_append(f->out, "!(");
    if (condition->size) xdc_append_n(f->out, condition->data, condition->size);
    else xdc_append_n(f->out, b->body.data + b->condition_start, b->condition_end - b->condition_start);
    if (negate) xdc_append(f->out, ")");
}
static bool cil_flow_copy(cil_flow *f, size_t node, size_t edge, unsigned indent)
{
    const cil_block *b = f->c->blocks + node;
    return cil_flow_span(f, b, b->edges[edge].copies_start, b->edges[edge].copies_end, indent);
}
/* This exact IL proof permits moving one unchecked int local induction update
 * into the for iterator. The single latch and absence of a bypass backedge are
 * established separately by natural-loop analysis. */
static bool cil_flow_update(cil_flow *f, const cil_flow_loop *loop, size_t *start, xdc_buffer *update)
{
    const cil_block *b = f->c->blocks + loop->latch;
    const cil_ins *a, *step, *op, *store;
    size_t end = b->end, local, destination;
    int64_t amount;
    if (loop->latches != 1 || b->edge_count != 1 || b->edges[0].target != loop->header || b->edges[0].copies_end != b->edges[0].copies_start) return false;
    if (cil_branch(f->c->instructions[end - 1].decoded.opcode)) --end;
    if (end - b->first < 4) return false;
    a = f->c->instructions + end - 4;
    step = a + 1; op = a + 2; store = a + 3;
    if (a->decoded.opcode >= 0x06 && a->decoded.opcode <= 0x09) local = a->decoded.opcode - 0x06;
    else if (a->decoded.opcode == 0x11 || a->decoded.opcode == 0xfe0c) local = (size_t)a->decoded.operands[0].value;
    else return false;
    if (store->decoded.opcode >= 0x0a && store->decoded.opcode <= 0x0d) destination = store->decoded.opcode - 0x0a;
    else if (store->decoded.opcode == 0x13 || store->decoded.opcode == 0xfe0e) destination = (size_t)store->decoded.operands[0].value;
    else return false;
    if (local != destination || local >= f->c->method->local_count || f->c->method->locals[local].kind != XXDECOMPILER_TYPE_I4 ||
        a->stack_before || (op->decoded.opcode != 0x58 && op->decoded.opcode != 0x59)) return false;
    if (step->decoded.opcode >= 0x15 && step->decoded.opcode <= 0x1e) amount = (int64_t)step->decoded.opcode - 0x16;
    else if (step->decoded.opcode == 0x1f || step->decoded.opcode == 0x20) amount = step->decoded.operands[0].value;
    else return false;
    if (amount < -2147483647 || amount > 2147483647 || !amount) return false;
    *start = a->source_start;
    xdc_printf(update, "__xdc_l%zu = unchecked(__xdc_l%zu %s %" PRId64 ")", local, local, op->decoded.opcode == 0x58 ? "+" : "-", amount);
    return !update->status;
}

static bool cil_flow_region(cil_flow *f, size_t node, size_t stop, const cil_flow_scope *scope, unsigned indent);
/* Edge actions are evaluated before choosing a lexical continuation; phi slots
 * are assigned on their original edges even for break/continue and diamonds. */
static bool cil_flow_edge_region(cil_flow *f, size_t from, size_t edge, size_t stop, const cil_flow_scope *scope, unsigned indent)
{
    size_t target = f->c->blocks[from].edges[edge].target;
    if (!cil_flow_copy(f, from, edge, indent)) return false;
    if (scope && target == scope->loop->exit) { cil_flow_indent(f->out, indent); xdc_append(f->out, "break;\n"); return !f->out->status; }
    if (scope && target == scope->continuation) { cil_flow_indent(f->out, indent); xdc_append(f->out, "continue;\n"); return !f->out->status; }
    if (target == stop) return true;
    return cil_flow_region(f, target, stop, scope, indent);
}
static bool cil_flow_join_paths(cil_flow *f, size_t node, size_t join, size_t stop, const cil_flow_scope *scope,
                                unsigned char *state, unsigned nesting)
{
    const cil_block *b;
    size_t i;
    if (!cil_flow_step(f)) return false;
    if (node == join || node == stop || node == f->n || node == scope->loop->exit || node == scope->continuation) return true;
    if (nesting > f->n || f->visited[node] || state[node] == 1) return false;
    if (state[node] == 2) return true;
    state[node] = 1;
    if (f->loops[node].members && node != scope->loop->header) {
        if (!cil_flow_join_paths(f, f->loops[node].exit, join, stop, scope, state, nesting + 1)) return false;
    } else {
        b = f->c->blocks + node;
        for (i = 0; i < b->edge_count; ++i)
            if (!cil_flow_join_paths(f, b->edges[i].target, join, stop, scope, state, nesting + 1)) return false;
    }
    state[node] = 2;
    return true;
}
/* A break/return arm does not prevent its sibling's normal paths from joining
 * later in the loop. Global postdominance sees the loop exit in this case.
 * Find a nearer common continuation, then prove that every bypass terminates
 * or takes an explicit lexical escape. Cycles are rejected, except nested
 * natural loops which are represented by their already proven exit. */
static size_t cil_flow_context_join(cil_flow *f, size_t node, size_t stop, const cil_flow_scope *scope)
{
    size_t distances[2][512], queue[512], side, i, best = f->join[node], score = SIZE_MAX;
    unsigned char state[512];
    const cil_block *b = f->c->blocks + node;
    if (scope && stop < f->n && stop != scope->continuation && scope->loop->members[stop]) {
        bool joins;
        memset(state, 0, f->n);
        joins = cil_flow_join_paths(f, b->edges[0].target, stop, stop, scope, state, 0);
        memset(state, 0, f->n);
        if (joins && cil_flow_join_paths(f, b->edges[1].target, stop, stop, scope, state, 0)) return stop;
    }
    if (!scope || (best < f->n && scope->loop->members[best] && best != scope->continuation)) return best;
    for (side = 0; side < 2; ++side) {
        size_t read = 0, count = 0, start = b->edges[side].target;
        for (i = 0; i < f->n; ++i) distances[side][i] = SIZE_MAX;
        if (start != scope->loop->exit && start != scope->continuation && start != stop) {
            distances[side][start] = 0;
            queue[count++] = start;
        }
        while (read < count) {
            size_t current = queue[read++], edge;
            const cil_block *other = f->c->blocks + current;
            for (edge = 0; edge < other->edge_count; ++edge) {
                size_t target = other->edges[edge].target;
                if (!cil_flow_step(f)) return best;
                if (target == scope->loop->exit || target == scope->continuation || target == stop || f->visited[target] ||
                    !scope->loop->members[target] || distances[side][target] != SIZE_MAX) continue;
                distances[side][target] = distances[side][current] + 1;
                queue[count++] = target;
            }
        }
    }
    for (i = 0; i < f->n; ++i) if (!f->visited[i] && distances[0][i] != SIZE_MAX && distances[1][i] != SIZE_MAX &&
        distances[0][i] + distances[1][i] < score) {
        if (!cil_flow_step(f)) return best;
        memset(state, 0, f->n);
        if (!cil_flow_join_paths(f, b->edges[0].target, i, stop, scope, state, 0)) continue;
        memset(state, 0, f->n);
        if (!cil_flow_join_paths(f, b->edges[1].target, i, stop, scope, state, 0)) continue;
        best = i;
        score = distances[0][i] + distances[1][i];
    }
    return best;
}
static bool cil_flow_emit_loop(cil_flow *f, const cil_flow_loop *loop, unsigned indent)
{
    const cil_block *header = f->c->blocks + loop->header;
    cil_flow_scope scope;
    xdc_buffer condition, update;
    size_t first = SIZE_MAX, prefix = header->source_end, inside = SIZE_MAX, i;
    bool pure, pretest = false, posttest = false, counted = false, result = false;
    memset(&scope, 0, sizeof(scope));
    scope.loop = loop;
    scope.continuation = loop->header;
    scope.update_block = scope.test_block = SIZE_MAX;
    xdc_buffer_init(&condition, f->c->options->max_output_bytes);
    xdc_buffer_init(&update, f->c->options->max_output_bytes);
    pure = cil_flow_condition(f, loop->header, &condition, &first, &prefix);
    if (!pure) { xdc_buffer_free(&condition); xdc_buffer_init(&condition, f->c->options->max_output_bytes); }
    if (header->edge_count == 2) {
        for (i = 0; i < 2; ++i) if (loop->members[header->edges[i].target]) inside = i;
        pretest = inside != SIZE_MAX && header->edges[1 - inside].target == loop->exit &&
                  (header->edges[inside].target != loop->header || (pure && first == header->first));
    }
    if (pretest && pure && first == header->first && header->depth == 0 &&
        header->edges[0].copies_start == header->edges[0].copies_end && header->edges[1].copies_start == header->edges[1].copies_end) {
        counted = !header->condition_effects && cil_flow_update(f, loop, &scope.update_start, &update);
        if (counted) scope.update_block = loop->latch;
        cil_flow_indent(f->out, indent);
        xdc_append(f->out, counted ? "for (; " : "while (");
        cil_flow_condition_text(f, header, &condition, inside != 0);
        if (counted) { xdc_append(f->out, "; "); xdc_append_n(f->out, update.data, update.size); }
        xdc_append(f->out, ")\n");
        cil_flow_indent(f->out, indent); xdc_append(f->out, "{\n");
        f->visited[loop->header] = 1;
        result = cil_flow_edge_region(f, loop->header, inside, loop->header, &scope, indent + 1);
        cil_flow_indent(f->out, indent); xdc_append(f->out, "}\n");
        goto done;
    }
    if (!pretest && loop->latches == 1) {
        const cil_block *latch = f->c->blocks + loop->latch;
        if (latch->edge_count == 2 && latch->depth == 0 &&
            ((latch->edges[0].target == loop->header && latch->edges[1].target == loop->exit) ||
             (latch->edges[1].target == loop->header && latch->edges[0].target == loop->exit)) &&
            latch->edges[0].copies_start == latch->edges[0].copies_end && latch->edges[1].copies_start == latch->edges[1].copies_end) {
            /* A do/while continue jumps to its test, so all other edges into
             * the body header would have a different meaning. */
            posttest = true;
            for (i = 0; i < f->n; ++i) if (loop->members[i] && i != loop->latch && cil_flow_has_edge(f, i, loop->header)) posttest = false;
            if (posttest) {
                xdc_buffer_free(&condition); xdc_buffer_init(&condition, f->c->options->max_output_bytes);
                prefix = latch->source_end;
                pure = cil_flow_condition(f, loop->latch, &condition, &first, &prefix);
                if (!pure) { xdc_buffer_free(&condition); xdc_buffer_init(&condition, f->c->options->max_output_bytes); }
                /* Continue-to-latch is safe only if it has no statements
                 * before the condition; otherwise retain the general loop. */
                if (loop->latch != loop->header && prefix != latch->source_start) posttest = false;
            }
        }
        if (posttest) {
            scope.test_block = loop->latch;
            scope.test_start = prefix;
            scope.continuation = loop->latch;
            cil_flow_indent(f->out, indent); xdc_append(f->out, "do\n");
            cil_flow_indent(f->out, indent); xdc_append(f->out, "{\n");
            result = cil_flow_region(f, loop->header, loop->latch, &scope, indent + 1);
            if (loop->header == loop->latch) {
                f->visited[loop->header] = 1;
                result = cil_flow_span(f, latch, latch->source_start, prefix, indent + 1);
            } else if (result) {
                f->visited[loop->latch] = 1;
                result = cil_flow_span(f, latch, latch->source_start, prefix, indent + 1);
            }
            cil_flow_indent(f->out, indent); xdc_append(f->out, "} while (");
            cil_flow_condition_text(f, latch, &condition, latch->edges[0].target != loop->header);
            xdc_append(f->out, ");\n");
            goto done;
        }
    }
    /* A materialized test (calls, writes, checked operations or stack phis)
     * executes at the start of each iteration. No expression is moved. */
    cil_flow_indent(f->out, indent); xdc_append(f->out, "while (true)\n");
    cil_flow_indent(f->out, indent); xdc_append(f->out, "{\n");
    if (pretest) {
        f->visited[loop->header] = 1;
        if (!cil_flow_span(f, header, header->source_start, header->source_end, indent + 1)) goto done;
        cil_flow_indent(f->out, indent + 1); xdc_append(f->out, "if (");
        { xdc_buffer empty; memset(&empty, 0, sizeof(empty)); cil_flow_condition_text(f, header, &empty, inside == 0); }
        xdc_append(f->out, ")\n");
        cil_flow_indent(f->out, indent + 1); xdc_append(f->out, "{\n");
        if (!cil_flow_copy(f, loop->header, 1 - inside, indent + 2)) goto done;
        cil_flow_indent(f->out, indent + 2); xdc_append(f->out, "break;\n");
        cil_flow_indent(f->out, indent + 1); xdc_append(f->out, "}\n");
        result = cil_flow_edge_region(f, loop->header, inside, loop->header, &scope, indent + 1);
    } else result = cil_flow_region(f, loop->header, loop->header, &scope, indent + 1);
    cil_flow_indent(f->out, indent); xdc_append(f->out, "}\n");
done:
    xdc_buffer_free(&condition);
    xdc_buffer_free(&update);
    return result && !f->out->status;
}
static bool cil_flow_region(cil_flow *f, size_t node, size_t stop, const cil_flow_scope *scope, unsigned indent)
{
    bool first_node = true;
    if (++f->recursion > 128) { --f->recursion; return false; }
    while (node != f->n && (node != stop || first_node)) {
        const cil_block *b = f->c->blocks + node;
        size_t prefix = b->source_end, first = SIZE_MAX;
        xdc_buffer condition;
        bool pure = false;
        if (!cil_flow_step(f)) goto failed;
        first_node = false;
        if (node >= f->n || !b->reached || f->visited[node]) goto failed;
        if (f->loops[node].members && (!scope || node != scope->loop->header)) {
            if (!cil_flow_emit_loop(f, f->loops + node, indent)) goto failed;
            node = f->loops[node].exit;
            if (node == stop) break;
            continue;
        }
        if (scope && scope->test_block == node) break;
        f->visited[node] = 1;
        xdc_buffer_init(&condition, f->c->options->max_output_bytes);
        if (b->edge_count == 2) {
            pure = cil_flow_condition(f, node, &condition, &first, &prefix);
            if (!pure) { prefix = b->source_end; xdc_buffer_free(&condition); xdc_buffer_init(&condition, f->c->options->max_output_bytes); }
        }
        if (scope && scope->update_block == node && prefix > scope->update_start) prefix = scope->update_start;
        if (!cil_flow_span(f, b, b->source_start, prefix, indent)) { xdc_buffer_free(&condition); goto failed; }
        if (!b->edge_count) { xdc_buffer_free(&condition); --f->recursion; return true; }
        if (b->edge_count == 1) {
            size_t target = b->edges[0].target;
            xdc_buffer_free(&condition);
            if (!cil_flow_copy(f, node, 0, indent)) goto failed;
            if (scope && target == scope->loop->exit) { cil_flow_indent(f->out, indent); xdc_append(f->out, "break;\n"); break; }
            if (scope && target == scope->continuation) { cil_flow_indent(f->out, indent); xdc_append(f->out, "continue;\n"); break; }
            if (target == stop) break;
            node = target;
        } else {
            size_t join = cil_flow_context_join(f, node, stop, scope);
            size_t arm = 0;
            bool one_arm = false;
            bool result;
            if (!scope || (join != scope->loop->exit && join != scope->continuation)) {
                if (b->edges[0].target == join && b->edges[0].copies_start == b->edges[0].copies_end) { one_arm = true; arm = 1; }
                else if (b->edges[1].target == join && b->edges[1].copies_start == b->edges[1].copies_end) one_arm = true;
            }
            cil_flow_indent(f->out, indent); xdc_append(f->out, "if (");
            cil_flow_condition_text(f, b, &condition, one_arm && arm == 1);
            xdc_append(f->out, ")\n");
            cil_flow_indent(f->out, indent); xdc_append(f->out, "{\n");
            result = cil_flow_edge_region(f, node, arm, join, scope, indent + 1);
            cil_flow_indent(f->out, indent); xdc_append(f->out, "}\n");
            if (!one_arm) {
                cil_flow_indent(f->out, indent); xdc_append(f->out, "else\n");
                cil_flow_indent(f->out, indent); xdc_append(f->out, "{\n");
                if (result) result = cil_flow_edge_region(f, node, 1, join, scope, indent + 1);
                cil_flow_indent(f->out, indent); xdc_append(f->out, "}\n");
            }
            xdc_buffer_free(&condition);
            if (!result) goto failed;
            if (join == stop || join == f->n || (scope && (join == scope->loop->exit || join == scope->continuation))) break;
            node = join;
        }
    }
    --f->recursion;
    return !f->out->status;
failed:
    --f->recursion;
    return false;
}
static bool cil_structured_body(cil_context *c, xdc_buffer *output)
{
    cil_flow f;
    size_t i, cells;
    bool result = false;
    memset(&f, 0, sizeof(f));
    f.c = c; f.n = c->block_count; f.words = (f.n + 64) / 64; f.out = output;
    /* Larger or exceptional graphs retain their proven lexical CFG emitter.
     * This cap bounds both quadratic storage and fixed-point analysis work. */
    if (c->options->syntax != XXDECOMPILER_SYNTAX_ILSPY || c->method->exception_handler_count || f.n > 512) return false;
    if (f.n == 1 && c->blocks[0].reached && c->blocks[0].edge_count == 1 && c->blocks[0].edges[0].target == 0) {
        xdc_append(output, "    while (true)\n    {\n");
        result = cil_flow_span(&f, c->blocks, c->blocks[0].source_start, c->blocks[0].source_end, 2) && cil_flow_copy(&f, 0, 0, 2);
        xdc_append(output, "    }\n");
        return result && !output->status;
    }
    for (i = 0; i < f.n; ++i) if (c->blocks[i].reached) {
        const cil_block *b = c->blocks + i;
        if (b->edge_count > 2 || (b->edge_count == 2 && !b->condition_end)) return false;
    }
    cells = (f.n + 1) * f.words;
    f.dom = (uint64_t *)calloc(cells, sizeof(*f.dom));
    f.post = (uint64_t *)calloc(cells, sizeof(*f.post));
    f.visited = (unsigned char *)calloc(f.n, 1);
    f.loops = (cil_flow_loop *)calloc(f.n, sizeof(*f.loops));
    f.join = (size_t *)malloc(f.n * sizeof(*f.join));
    if (!f.dom || !f.post || !f.visited || !f.loops || !f.join) goto done;
    if (!cil_flow_analyze(&f) || !cil_flow_region(&f, 0, f.n, NULL, 1)) goto done;
    for (i = 0; i < f.n; ++i) if (c->blocks[i].reached && !f.visited[i]) goto done;
    result = !output->status && f.work <= CIL_FLOW_WORK_LIMIT;
done:
    if (f.loops) for (i = 0; i < f.n; ++i) free(f.loops[i].members);
    free(f.dom); free(f.post); free(f.visited); free(f.loops); free(f.join);
    return result;
}
#undef CIL_FLOW_WORK_LIMIT
