typedef unsigned char Bytecode;

struct Variable;
struct ModelVariable;
struct IrNode;

// One-for-all array type
typedef struct {
    int size;
    int len;
    union {
        Bytecode * code;
        char ** str;
        intptr_t * arg;
        struct Variable * var;
        struct ModelVariable * mvar;
        struct IrNode * node;
    } vals;
} Array;

extern Array * argstack;

typedef intptr_t (* PrimGroupCb)(Array * ctx, Bytecode cmd, int expr_idx);
extern PrimGroupCb prim_group_cb[];

// expr_index: start of expr in argslist; expr_start: start of expr in code
typedef intptr_t (* ModelPrimGroupCb)(Array * vars_model, Bytecode cmd, int expr_idx, int expr_start);
extern ModelPrimGroupCb model_prim_group_cb[];

// Expose first primitive on base group
//#define PRIM_CALL (1 << 5)
extern intptr_t PRIM_CALL, PRIM_RETURN; // follow dynamic definition

typedef enum CoreCmd {
    PUSH0,
    EVAL1, // These must be properly 3-bit+1 aligned`
    EVAL2,
    EVAL3,
    EVAL4,
    EVAL5,
    EVAL6,
    PUSH1,
    PUSHB,
    PUSH2B,
    PUSH3B,
    PUSHW,
    STRB,
    STR2B,
    STR3B,
    STRW,
    LBLB,
    LBL2B,
    LBL3B,
    LBLW,
    PUSH_RESULT, // for subexprs
    REFB,
    REF2B,
    REF3B,
    REFW,
    SKIP,
    EVAL,
    DONE, // at end of block, so reset varstack
    N_CMDS
} CoreCmd;

int add_primitive_group(PrimGroupCb cb, ModelPrimGroupCb modelcb);
int add_primitive(char * name, int prim_group, int idx);

void register_base_prims();
void register_int_prims();

extern Array * code;
extern int pc;

extern Array * unique_strings;
int unique_string(char * str);

// Add a no-arg command
void void_cmd(Bytecode cmd);
void byte_cmd(Bytecode cmd, int8_t arg);
void long_cmd(Bytecode cmd, int32_t arg); // actually 3-bit
// Fit a command into byte, short, long, or word size
void fit_cmd(Bytecode cmd, intptr_t arg);

Bytecode bytecode_for_primitive(char * prim);
Bytecode bytecode_for_primitive2(char * prim); // dynamic rewrite

int parse(FILE * file, int depth);

intptr_t run_code(Array * ctx);


extern intptr_t UndefinedType, TypeType, PrimitiveType, LabelType, StringType, IntType, CtxType, FunctionType;
extern intptr_t UQSTR_CLOSURE, UQSTR_PARENT;
