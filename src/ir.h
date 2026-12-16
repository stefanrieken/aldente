
// This may end up getting exposed to userland as the main Node structure at least for macros.
// Question is whether we then would prefer full pointers over alignment.
// It may not matter as it will be accessed via functions anyway.
typedef struct IrNode {
    Bytecode type; // : 8;
    int next; // : 24;
    Value value; // : 32; // and / or see Unpair for inspiration to in-line strings
} IrNode;

typedef struct IrBlock {
    struct IrBlock * parent;
    IrNode * exprs;
} IrBlock;

extern Array * nodes;
extern IrBlock * blk;

void ir_init();

IrNode * ir_node (Bytecode type, Value value);
IrNode * ir_chain (IrNode * prev, Bytecode type, Value value);
IrBlock * ir_block_new(IrBlock * parent);
