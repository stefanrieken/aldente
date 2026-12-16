#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <inttypes.h>

#include "pasta.h"
#include "vars.h"
#include "ir.h"

Array * nodes;

// Keep a global block parse state. Mostly because
// a) we can afford it because it tracks its own parent; and
// b) I was too lazy to make it part of parse args; but also
// c) this can be largely abstracted through function calls
IrBlock * blk;
IrNode * blk_prev_node;

IrNode * expr, * prev;

void ir_init() {
    nodes = calloc(sizeof(IrNode), 1);
    blk = NULL;
    blk_prev_node = NULL;
    expr = NULL; prev = NULL;
}

IrNode * ir_node(Bytecode type, Value value) {
    if (nodes->size <= nodes->len) {
        nodes->size += 256;
        nodes->vals.node = realloc(nodes->vals.node, sizeof(IrNode) * nodes->size);
    }
    //printf("Size: %d len: %d\n", nodes->size, nodes->len);

    IrNode * result = &nodes->vals.node[nodes->len++];
    result->type = type;
    result->value = value;
    result->next = 0;
    return result;
}

static void print_node(IrNode * n);

static
void print_block(IrBlock * block) {
    IrNode * n2 = block->exprs;
    while (n2 != NULL) {
        print_node((IrNode *) n2->value.str);
        if (n2->next == 0) n2 = NULL;
        else n2 += n2->next;
    }
}

static
void print_node(IrNode * n) {
    while (n != NULL) {
        if(n->type == STRB || n->type == LBLB || n->type == REFB) printf("%s ", unique_strings->vals.str[n->value.i]);
        else if(n->type == PUSHB) printf("%" PRIdPTR " ", n->value.i);
        else if(n->type == SKIP) {
            printf(" { ");
            print_block((IrBlock *) n->value.str);
            printf(" } ");
        }
        else if(n->type == PUSH_RESULT) {
            printf(" ( ");
            print_block((IrBlock *) n->value.str);
            printf(" ) ");
        }
        else if(n->type >= N_CMDS) printf("[prim %" PRIdPTR "] ", n->value.i);
        else printf("? %d ", n->type);
        if (n->next != 0) {
            n += n->next;
        } else n = NULL;
    }
    printf("\n");
}


static
IrNode * ir_block_chain_expr(IrBlock * blk, IrNode * expr) {
    IrNode * expr_node = ir_node(SKIP, (Value)(intptr_t) expr);
    if (blk_prev_node == NULL) {blk->exprs = expr_node; }
    else { blk_prev_node->next = expr_node - blk_prev_node; }
    return expr_node; // new blk_prev
}

void ir_expr_append(Bytecode type, Value value) {
    if (prev == NULL) {
        expr = ir_node(type, value);
        prev = expr;
    } else {
        prev->next = ir_node(type,value) - prev;
        prev += prev->next;
    }
}

static
IrBlock * ir_block_new(IrBlock * parent) {
    // Squeeze fit the block struct in node memory
    int n_allocs = sizeof(IrBlock) / sizeof(IrNode);
    if (sizeof(IrBlock) % sizeof(IrNode)) n_allocs++;

    if (nodes->size < nodes->len + n_allocs) {
        nodes->size += 256;
        nodes->vals.node = realloc(nodes->vals.node, sizeof(IrNode) * nodes->size);
    }

    IrBlock * result = (IrBlock *) &nodes->vals.node[nodes->len];
    nodes->len += n_allocs;

    result->parent = parent;
    result->exprs = NULL;
    return result;
}

void ir_block_open_sub() {
    blk = ir_block_new(blk);
    blk_prev_node = NULL;

    prev=NULL; expr=NULL;
}

void ir_block_close_sub() {
    blk = blk->parent;

    // Wind back to the end of exprs...
    blk_prev_node = blk->exprs;
    if (blk_prev_node == NULL) return;
    while (blk_prev_node->next != 0) {
        blk_prev_node += blk_prev_node->next;
    }
    // And to the end of that expr... TODO TODO: a WIP expression is not yet added to the block, so is lost on parse recursion! Better to do all work directly on the IrBlock
    expr = (IrNode *) blk_prev_node->value.str;
    prev = expr;
    while (prev != NULL && prev->next != 0) {
        prev += prev->next;
    }
}

void ir_block_add_current_expr() {
    blk_prev_node = ir_block_chain_expr(blk, expr);

    printf("Parsed node: ");
    print_node(expr);
    expr = NULL; prev = NULL; // TODO do something with the result
}
