#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>

#include "pasta.h"
#include "vars.h"
#include "ir.h"

Array * nodes;

IrBlock * blk;

void ir_init() {
    nodes = calloc(sizeof(IrNode), 1);
    blk = NULL;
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
    return result;
}

IrNode * ir_chain(IrNode * n, Bytecode type, Value value) {
    if (n == NULL) printf("WARN: prev node is null\n");
    n->next = ir_node(type, value) - n;
    return n + n->next;
}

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
