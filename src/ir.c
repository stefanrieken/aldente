#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <inttypes.h>

#include "pasta.h"
#include "vars.h"
#include "ir.h"

Array * nodes;

#define node(n) (&nodes->vals.node[n])
#define index(n) (n - nodes->vals.node)

// Keep a global block parse state. Mostly because
// a) we can afford it because it tracks its own parent; and
// b) I was too lazy to make it part of parse args; but also
// c) this can be largely abstracted through function calls

int active_block;

void ir_init() {
    nodes = calloc(sizeof(IrNode), 1);

    active_block = -1;
}

// Do this before having any pointers in hand.
// By reserving all required space at once, there are no unexpected reallocs in between
void reserve_node_space(int n) {
    if (nodes->size < nodes->len+n) {
        nodes->size += 256;
        nodes->vals.node = realloc(nodes->vals.node, sizeof(IrNode) * nodes->size);
    }
}

// This allocates a single node BUT may move all of node memory as a side effect.
// So be careful to first call reserve_node_space(n) as per its instructions.
IrNode * ir_node(Bytecode type, Value value) {
    reserve_node_space(1);

    IrNode * result = &nodes->vals.node[nodes->len++];
    result->type = type;
    result->value = value;
    result->next = index(result); // Assume circular sentinel until used otherwise
    return result;
}

static void print_node(IrNode * n);

static
void print_block(IrBlock * block) {
    IrNode * s = node(block->exprs); // use the empty tail as sentinel here
    IrNode * n = node(s->next);

    while (n != s) {
        print_node(node(n->value.i));
        n = node(n->next);
    }
}

static
void print_node(IrNode * tail) {
    IrNode * s = node(tail->next); // the sentinel
    IrNode * n = node(s->next);

    while (n != s) {
        if(n->type == STRB || n->type == LBLB || n->type == REFB) printf("%s ", unique_strings->vals.str[n->value.i]);
        else if(n->type == PUSHB) printf("%" PRIdPTR " ", n->value.i);
        else if(n->type == SKIP) {
            printf(" { ");
            print_block((IrBlock *) node(n->value.i));
            printf(" } ");
        }
        else if(n->type == PUSH_RESULT) {
            printf(" ( ");
            print_block((IrBlock *) node(n->value.i));
            printf(" ) ");
        }
        else if(n->type >= N_CMDS) printf("[prim %" PRIdPTR "] ", n->value.i);
        else printf("? %d ", n->type);

        n = node(n->next);
    }
    printf("\n");
}


void ir_expr_append(Bytecode type, Value value) {
    reserve_node_space(1);

    IrBlock * blk = (IrBlock *) node(active_block);
    IrNode * exprs = node(blk->exprs);
    IrNode * expr = node(exprs->value.i); // expr starts at its tail
    IrNode * s = node(expr->next);    // sentinel

    // append circular == insert
    IrNode * insert = ir_node(type, value);
    expr->next = index(insert);
    insert->next = index(s);
    // and update tail
    exprs->value.i = index(insert);
}

static
IrBlock * ir_block_new(int parent) {
    // Squeeze fit the block struct in node memory
    int n_allocs = sizeof(IrBlock) / sizeof(IrNode);
    if (sizeof(IrBlock) % sizeof(IrNode)) n_allocs++;

    // Reserve space for IrBlock and two more nodes created below
    reserve_node_space(n_allocs + 2);

    IrBlock * result = (IrBlock *) &nodes->vals.node[nodes->len];
    nodes->len += n_allocs;

    IrNode * exprs = ir_node(0, (Value)(intptr_t) 0);
    exprs->value.i = index(ir_node(0, (Value)(intptr_t) 0)); // The expr's sentinel

    result->parent = parent;
    result->exprs = index(exprs);

    return result;
}

void ir_block_open_sub() {
    active_block = index((IrNode *) ir_block_new(active_block));
}

void ir_block_close_sub(Bytecode as_type) {
    int child = active_block;
    active_block = ((IrBlock *) node(active_block))->parent;

    ir_expr_append(as_type, (Value)(intptr_t) child);
}

void ir_block_expr_done() {

    reserve_node_space(2);

    IrBlock * blk = (IrBlock *) node(active_block);
    IrNode * exprs = node(blk->exprs);
    IrNode * expr = node(exprs->value.i);

    // start next expression node:

    // exprs is a circular linked list, so append == insert:
    IrNode * next = node(exprs->next);
    IrNode * inserted = ir_node(0, (Value)(intptr_t)NULL);
    inserted->next = index(next);
    exprs->next = index(inserted);
    // move the tail
    blk->exprs = index(inserted);

    inserted->value.i = index(ir_node(0, (Value)(intptr_t) 0)); // The expr's sentinel

    printf("Parsed node: ");
    print_node(expr);
}
