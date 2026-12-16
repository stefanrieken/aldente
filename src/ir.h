/**
 * Node-based Intermediate Representation.
 *
 * This presently creates its own model alongside those of model.h / model.c ,
 * for now merely as a formal exercise. Eventually it should facilitate macro-
 * like transformations (aka 'micros') that also perform compile time analysis,
 * and ultimately this should allow us to sequence out a final bytecode form.
 *
 * This should replace resp. the "dry run" primitives from model.h / model.c
 * and the direct code generation from parse.c , eventually.
 *
 * The short lifespan of the list nodes allows for all of the node space to
 * be regularly cleared without requiring a garbage collector.
 */


/**
 * This linked-list representation differs slightly from the standard LISP one,
 * because `next` field will never hold a value other than a node pointer.
 * As we use relative offsets rather than real pointers here, we can afford to
 * make `next` smaller than word size to align this struct.
 */
typedef struct IrNode {
    Bytecode type; // : 8;
    int next; // : 24;    // We use this as a relative offset
    Value value; // : 32; // and / or see Unpair for inspiration to in-line strings
} IrNode;

/**
 * Blocks require some extra admin that warrants a dedicated struct.
 * Think of their model dictionary and function vs block state. (Not yet added!)
 * 
 * As we happen to allow for a subexpression to be multiple sequential expressions,
 * we simply use the same "block" struct to register those, too.
 *
 * We presently simply squeeze theze structures onto the node "stack", so that
 * it coincides with the common node lifecycle.
 */
typedef struct IrBlock {
    struct IrBlock * parent;
    IrNode * exprs;
} IrBlock;

extern Array * nodes;
extern IrBlock * blk;

void ir_init();

// IrNode * ir_node (Bytecode type, Value value);
// IrNode * ir_chain (IrNode * prev, Bytecode type, Value value); // preferably use:
void ir_expr_append(Bytecode type, Value value);

// IrBlock * ir_block_new(IrBlock * parent); // preferably use:
void ir_block_open_sub();
void ir_block_close_sub();

// IrNode * ir_block_chain_expr(IrBlock * blk, IrNode * blk_prev, IrNode * expr); // preferably use:
void ir_block_add_current_expr();
