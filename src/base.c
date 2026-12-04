#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>

#include "pasta.h"
#include "vars.h"
#include "model.h"

int PRIM_CALL;

enum {
    CALL, DEFINE, SET, RETURN, IF, LOOP, PRINT, LS
};

intptr_t base_prim_group_cb(Array * ctx, Bytecode cmd, int expr_idx) {
    intptr_t result = 0;
    switch(cmd) {
        case CALL:
            printf("Function calls not yet implemented\n");
            break;
        case DEFINE:
            result = define(ctx, (UniqueString) argstack->vals.arg[expr_idx+1], (Value) argstack->vals.arg[expr_idx+2]);
            break;
        case SET:
            result = argstack->vals.arg[expr_idx+2];
            lookup(ctx, (UniqueString) argstack->vals.arg[expr_idx+1])->value.i = result;
            break;
        case RETURN:
            result = argstack->vals.arg[expr_idx+1];
            break;
        case IF:
            if (argstack->vals.arg[expr_idx+1]) {
                int saved_pc = pc;
                int saved_ctx = ctx->len;
                pc = argstack->vals.arg[expr_idx+2]; // TODO don't just assume arg is a block (parse time enforce?)
                result = run_code(ctx);
                ctx->len = saved_ctx; // no new ctx, but keep new definitions local to block
                pc = saved_pc;
            } else if (argstack->len > expr_idx+3) {
                int saved_pc = pc;
                int saved_ctx = ctx->len;
                pc = argstack->vals.arg[expr_idx+3]; // TODO don't just assume arg is a block (parse time enforce?)
                result = run_code(ctx);
                ctx->len = saved_ctx; // no new ctx, but keep new definitions local to block
                pc = saved_pc;
            } else return 0;

            break;
        case LOOP:
            int saved_pc = pc;
            int saved_ctx = ctx->len;
            do {
                pc = argstack->vals.arg[expr_idx+1]; // TODO don't just assume arg is a block (parse time enforce?)
                result = run_code(ctx);
                ctx->len = saved_ctx; // no new ctx, but keep new definitions local to block
            } while(result);
            pc = saved_pc;
            break;
        case PRINT:
            result = argstack->vals.arg[expr_idx+1];
            printf("%s", (char *) result);
            break;
        case LS:
            printf("Runtime vars:");
            for (int i=0; i< ctx->len; i++) {
                printf(" %s", unique_strings->vals.str[ctx->vals.var[i].name]);
            }
            break;
    }

    return result;
}

extern Array * args_model;
extern int UndefinedType;
intptr_t model_base_prim_group_cb(Array * vars_model, Bytecode cmd, int expr_idx, int expr_start) {
    //printf("You have made it to the model base prim group cb\n");
    intptr_t result = UndefinedType;

    switch(cmd) {
        case DEFINE:;
            int uqstr = args_model->vals.mvar[expr_idx+1].val.i;
            //printf("Modeling var %s\n", unique_strings->vals.str[uqstr]);
            ModelValue * val = &args_model->vals.mvar[expr_idx+2];
            //printf("Value known: %d\n", val->flags & VALUE_KNOWN);
            ModelVariable * mv = mv_add_var(uqstr, args_model->vals.mvar[expr_idx+2].val);
            mv->flags = val->flags; // take over VALUE_KNOWN
            break;
    }

    // For now just take args and return unknown value
    args_model->len -= args_model->len-expr_idx;
    return result;
}

void register_base_prims() {
    int prim_group = add_primitive_group(base_prim_group_cb, model_base_prim_group_cb);
    PRIM_CALL = add_primitive("call", prim_group, CALL);
    add_primitive("define", prim_group, DEFINE);
    add_primitive("set", prim_group, SET);
    add_primitive("return", prim_group, RETURN);
    add_primitive("if", prim_group, IF);
    add_primitive("loop", prim_group, LOOP);
    add_primitive("print", prim_group, PRINT);
    add_primitive("ls", prim_group, LS);
}
