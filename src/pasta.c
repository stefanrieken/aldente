#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <inttypes.h>

#include "pasta.h"
#include "vars.h"
#include "model.h"
#include "ir.h"

Array * global_ctx;
Array * argstack;

Array * code;
int pc;

#define fetch_next() code[pc++]

// int == index into global ctx (idx allows for re-allocation)
// use intptr_t for easier cast to word-sized Value
intptr_t UndefinedType, TypeType, PrimitiveType, IntType, LabelType, StringType, CtxType, FunctionType;
intptr_t UQSTR_CLOSURE, UQSTR_PARENT;

// Dynamically register primitives so that they appear on (model) var stack.
// This allows both for the model stack to function as parse time lookup table,
// and for user defined values to shadow primitives.
int n_prim_groups;
PrimGroupCb prim_group_cb[8]; // max 3-bit prim group values
ModelPrimGroupCb model_prim_group_cb[8]; // max 3-bit prim group values

int add_primitive_group(PrimGroupCb cb, ModelPrimGroupCb modelcb) {
    prim_group_cb[n_prim_groups] = cb;
    model_prim_group_cb[n_prim_groups] = modelcb;
    return n_prim_groups++;
}

// Define on both runtime and model var stack
// Caller should still set type
int define_builtin(ModelVariable ** mv, char * name, Value val) {
    UniqueString uqstr_idx = unique_string(name);
    //char * str = unique_strings->vals.str[uqstr_idx];
    int var = define(global_ctx, uqstr_idx, val);
    *mv = mv_add_var(uqstr_idx, val);

    return var;
}

int add_primitive(char * name, int prim_group, int idx_in_group) {
    intptr_t val = (prim_group << 5) | idx_in_group;
    ModelVariable * mv;
    /* int var =*/ define_builtin(&mv, name, (Value) val);
    mv_set_type(mv, (Value) PrimitiveType, true);
    return val;
}

extern Array * vars_model;
Bytecode bytecode_for_primitive(char * name) {
    // Resolve primitive ref on model var stack; this allows for shadowing.
    // Effectively all of the _model_ stack should be in current scope,
    // so a simple front-to-back search should do
    int uqstr_idx = unique_string(name);

    //printf("Looking up var with uqstr #%d \'%s\' %d\n", uqstr_idx, name, vars_model->len);

    for (int i=vars_model->len-1; i>=0; i--) {
        ModelVariable * mv = &vars_model->vals.mvar[i];
        if (mv->name == uqstr_idx) {
            if (mv->type.i == PrimitiveType) { return (Bytecode) mv->val.i; }
            else return 0; // shadowed by other var; reflect that in the outcome`
        }
    }
    return 0; // since first group is core prims, zero is a good null value
}
// END dynamic prims

// I guess signed ints should work as follows:
// 1. Allow for a relatively short representation of e.g. -1, at the cost of, say, 255 or 65535
// 2. Perform sign extension on arg expansion
// 3. Will code ever contain an intptr_t sized int literal or direct pointer?
void add_cmd(Bytecode cmd, intptr_t arg, int arg_size) {
    if (code->len+arg_size+1 > code->size) { code->size += 256; code->vals.code = realloc(code->vals.code, code->size); }
    code->vals.code[code->len++] = cmd;
    while(arg_size > 0) {
        int shifted = (arg_size == 1) ? arg : (arg >> ((arg_size-1) * 8));
        code->vals.code[code->len++] = shifted & 0xFF; // big endian(!) to aid in variant decoding; see core.c
        //arg = arg >> 8;
        arg_size--;
    }
}

void void_cmd(Bytecode cmd) {
    add_cmd(cmd, 0, 0);
}


void byte_cmd(Bytecode cmd, int8_t arg) {
    add_cmd(cmd, arg, 1);
}

void short_cmd(Bytecode cmd, int16_t arg) {
    printf("short cmd\n");
    add_cmd(cmd, arg, 2);
}

// Store a 24-bit literal, save a byte :)
// This keeps unsigned 16-bit values like 65535 from turning into word size
// Of course this requires dedicated byte codes to be useful
void long_cmd(Bytecode cmd, int32_t arg) {
    add_cmd(cmd, arg, 3);
}

// For those days where you just want to push a pointer
void word_cmd(Bytecode cmd, intptr_t arg) {
    add_cmd(cmd, arg, sizeof(intptr_t));
}

void fit_cmd(Bytecode cmd, intptr_t arg) {
    if(arg <= 127) byte_cmd(cmd, arg);
    else if (arg <= 32767) short_cmd(cmd+1, arg);
    else if (arg <= 8338607) long_cmd(cmd+2, arg);
    else word_cmd(cmd+3, arg);
}

Array * unique_strings;

int unique_string(char * str) {
    for (int i=0;i<unique_strings->len;i++) {
        if(strcmp(unique_strings->vals.str[i], str) == 0) return i;
    }

    // Nothing found, so add
    if(unique_strings->len >= unique_strings->size) {
        unique_strings->size += 256;
        unique_strings->vals.str = realloc(unique_strings->vals.str, sizeof(char *) * unique_strings->size);
    }

    // store a (hopefully allocation efficient) copy
    unique_strings->vals.str[unique_strings->len] = strdup(str);

    return unique_strings->len++;
}

void add_builtin_types() {
    // Add built-in types so that we may typecheck in future
    // TODO but globablly keep the runtime types rather than the model stack ones,
    // as these are referred to in code. Keep a (struct or value) pointer to this.
    //
    // Types are weirdly self-referential, because we refer to them in code by their
    // offset on the (model or runtime) varstack -- which is still better than by a
    // direct pointer into the model varstack which may not be accessible at runtime.
    //
    // But the result is, types have their own index as their value.
    //
    // That is, at least until we make a more elaborate runtime accessible type struct.
    ModelVariable * un, * mv;

    UndefinedType = define_builtin(&un, "Undefined", (Value)(intptr_t) 0);

    TypeType = define_builtin(&mv, "Type", (Value)(intptr_t) 1);
    mv_set_type(un, (Value) TypeType, true);
    mv_set_type(mv, (Value) TypeType, true);

    PrimitiveType = define_builtin(&mv, "Primitive", (Value)(intptr_t) 2);
    mv_set_type(mv, (Value) TypeType, true);
    IntType = define_builtin(&mv, "Int", (Value)(intptr_t) 3);
    mv_set_type(mv, (Value) TypeType, true);
    LabelType = define_builtin(&mv, "Label", (Value)(intptr_t) 4);
    mv_set_type(mv, (Value) TypeType, true);
    StringType = define_builtin(&mv, "String", (Value)(intptr_t) 5);
    mv_set_type(mv, (Value) TypeType, true);

    CtxType = define_builtin(&mv, "Context", (Value)(intptr_t) 6);
    mv_set_type(mv, (Value) TypeType, true);
    FunctionType = define_builtin(&mv, "Function", (Value)(intptr_t) 7);
    mv_set_type(mv, (Value) TypeType, true);

    UQSTR_CLOSURE = unique_string("(closure)");
    UQSTR_PARENT  = unique_string("(parent)");
}

extern char * parse_error, * filename;
extern int line, col;
extern int buf;

extern Array * args_model;

void parse_and_run(FILE * file) {
    if (isatty(fileno(file))) printf("READY.\n> ");
    line=1; col=0;

    parse_error = NULL;
    buf = -1;

    while (parse(file, 0) != EOF) {
        if (parse_error) {
            if (isatty(fileno(file))) parse_error = NULL; // drop parsing of a file quickly
            else break;
            continue;
        }
        void_cmd(DONE);
        intptr_t result = run_code(global_ctx);
        if (isatty(fileno(file))) printf("[%" PRIdPTR "]\n> ", result);
/**/
        printf("And the IR variant:\n");
        ir_sequence_out();
        result = run_code(global_ctx);
/**/
        if (isatty(fileno(file))) printf("[%" PRIdPTR "]\n> ", result);
        code->len--; // remove DONE to append more (alternative: cleanup previous code)
        pc--; // same
    }
    if (isatty(fileno(file))) printf("\n");
}

int main (int argc, char ** argv) {
    unique_strings = calloc(sizeof(Array), 1);
    code = calloc(sizeof(Array), 1);

    pc = 0;
    argstack = malloc(sizeof(Array));
    argstack->size = 1024;
    argstack->vals.arg = (intptr_t*) malloc(sizeof(intptr_t)  * argstack->size);
    argstack->len = 0;

    global_ctx = calloc(sizeof(Array), 1);

    init_models(); // the model var- and argstack
    ir_init();     // the new alternative internal representation
    add_builtin_types();

    n_prim_groups = 1; // reserve first prim group to encode core commands
    register_base_prims();
    register_int_prims();

    FILE * file;
    for (int i=1;i<argc;i++) {
        if (strcmp(argv[i], "-") == 0) { filename="stdin"; parse_and_run(stdin); continue; }
        // else
        if ((file = fopen(argv[i], "r"))) {
            filename=argv[i];
            parse_and_run(file);
            fclose(file);
        }
    }

    if (argc == 1) {filename="stdin"; parse_and_run(stdin);}
}
