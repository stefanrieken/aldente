#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <inttypes.h>

#include "pasta.h"
#include "vars.h"
#include "model.h"

intptr_t PRIM_CALL, PRIM_RETURN;

enum {
    BIND, CALL, ARGS, DEFINE, SET, RETURN, IF, LOOP, PRINT, LS, ADD, SUB, DOLLAR, BNOT, LNOT
};

char num_buf[21]; // should fit 2^64

intptr_t base_prim_group_cb(Array * ctx, Bytecode cmd, int expr_idx) {
    intptr_t result = 0;
    int saved_pc;
    int saved_ctx;
    Variable * var;

    switch(cmd) {
        case BIND:
            // TODO if we are ever to do proper lookup by index,
            // then merely saving the closure's position won't tell us the
            // start of the parent context. Instead, we may be forced to make
            // a (stack) object after all, or to use negative offsets.
            result = define(ctx, UQSTR_CLOSURE, (Value) argstack->vals.arg[expr_idx+1]);
            break;
        case CALL:
            // Like 'if' etc., function invocation presently just extends the current ctx.
            // That is OK until you want to keep ctxs as structs. But that is for later.
            saved_pc = pc;
            saved_ctx = ctx->len;
            intptr_t closure = argstack->vals.arg[expr_idx+1]; // = index of closure at ctx
            define(ctx, UQSTR_PARENT, (Value) closure); // = index of closure at ctx
            pc = ctx->vals.var[closure].value.i;
            result = run_code(ctx);
            ctx->len = saved_ctx;
            pc = saved_pc;
            break;
        case ARGS:;
            int n = argstack->len - expr_idx;
            for (int i=expr_idx+1;i<argstack->len;i++) {
                UniqueString name = (UniqueString) argstack->vals.arg[i];
                Value val = (Value) argstack->vals.arg[i-n];
                define(ctx, name, val);
            }
            break;
        case DEFINE:
            result = argstack->vals.arg[expr_idx+2];
            define(ctx, (UniqueString) argstack->vals.arg[expr_idx+1], (Value) result);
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
                pc = argstack->vals.arg[expr_idx+2]; // TODO don't just assume arg is a block (parse time enforce)
                result = run_code(ctx);
                ctx->len = saved_ctx; // no new ctx, but keep new definitions local to block
                pc = saved_pc;
            } else if (argstack->len > expr_idx+3) {
                int saved_pc = pc;
                int saved_ctx = ctx->len;
                pc = argstack->vals.arg[expr_idx+3]; // TODO don't just assume arg is a block (parse time enforce)
                result = run_code(ctx);
                ctx->len = saved_ctx; // no new ctx, but keep new definitions local to block
                pc = saved_pc;
            } else return 0;

            break;
        case LOOP:
            saved_pc = pc;
            saved_ctx = ctx->len;
            do {
                pc = argstack->vals.arg[expr_idx+1]; // TODO don't just assume arg is a block (parse time enforce)
                result = run_code(ctx);
                ctx->len = saved_ctx; // no new ctx, but keep new definitions local to block
            } while(result);
            pc = saved_pc;
            break;
        case PRINT:
            for (int i=expr_idx+1;i<argstack->len;i++) {
                result = argstack->vals.arg[i];
                printf("%s", (char *) result);
            }
            break;
        case LS:
            printf("Runtime vars:");
            for (int i=0; i< ctx->len; i++) {
                printf(" %s", unique_strings->vals.str[ctx->vals.var[i].name]);
            }
            break;
        case ADD:
            var = lookup(ctx, (UniqueString) argstack->vals.arg[expr_idx+1]);
            var->value.i += argstack->vals.arg[expr_idx+2];
            result = var->value.i;
            break;
        case SUB:
            var = lookup(ctx, (UniqueString) argstack->vals.arg[expr_idx+1]);
            var->value.i -= argstack->vals.arg[expr_idx+2];
            result = var->value.i;
            break;
        case DOLLAR:
            // TODO allow optional args: ($ <base> <n_pos> val)
            sprintf(num_buf, "%" PRIdPTR, argstack->vals.arg[expr_idx+1]);
            result = (intptr_t) num_buf;
            break;
        case BNOT:
            result = ~(argstack->vals.arg[expr_idx+1]);
            break;
        case LNOT:
            result = !(argstack->vals.arg[expr_idx+1]);
            break;
    }

    return result;
}

extern Array * args_model;
extern char *parse_error;
intptr_t model_base_prim_group_cb(Array * vars_model, Bytecode cmd, int expr_idx, int expr_start) {
    //printf("You have made it to the model base prim group cb\n");
    intptr_t result = UndefinedType;
    ModelValue * val;
    ModelVariable * mv;
    intptr_t uqstr;

    switch(cmd) {
        case BIND:
            val = &args_model->vals.mvar[expr_idx+1];
            mv = mv_add_var(UQSTR_CLOSURE, val->val);
            mv->flags = val->flags;
            mv_set_type(mv, (Value) FunctionType, true);
            result = FunctionType;
            break;
        case CALL:
            val = &args_model->vals.mvar[expr_idx+1];
            if (val->type.i != FunctionType) { parse_error = "not a function"; }
            break;
        case ARGS:;
            int n_args = 0; // real number of args, so either with or without type info

            for (int i=expr_idx+1;i<args_model->len;i++) {
                val = &args_model->vals.mvar[i];
                if (val->type.i != LabelType) { parse_error = "not a label"; }
                if (!(val->flags & VALUE_KNOWN)) { parse_error = "not a static value"; }
                UniqueString name = (UniqueString) val->val.i;
                //printf("Modeling %s\n", unique_strings->vals.str[name]);
                mv = mv_add_var(name, (Value)(intptr_t) 0);
                mv->flags=IS_ARG; // no known value
               
                intptr_t t = UndefinedType; 
                if (i+1<args_model->len) {
                    val = &args_model->vals.mvar[i+1];
                    if(val->type.i == TypeType) {
                        if (!(val->flags & VALUE_KNOWN)) { parse_error = "not a static value"; }
                        //printf("setting user-defined type: %ld \n", val->val.i);
                        t = val->val.i;
                        i++;
                    }
                }

                mv_set_type(mv, (Value) t, false);
                n_args++;
            }

            // Now rewrite the expression for runtime, with type args removed.
            // NOTE: this is the first point where we rewrite a user expression at compile time.
            // We can afford this because we have (effectively) checked that all arguments are static.
            // The user may have provide a "static expression", but we just go with their KNOWN_VALUEs.
            code->len = expr_start+1; // keep 'args' but reconstruct its name arguments
            for (int i=0;i<n_args;i++) {
                //printf("Reconstructing arg %s\n", unique_strings->vals.str[vars_model->vals.mvar[vars_model->len - (n_args-i)].name]);
                fit_cmd(LBLB, vars_model->vals.mvar[vars_model->len - (n_args-i)].name);
            }
            byte_cmd(EVAL, n_args+1);

            break;
        case DEFINE:;
            uqstr = args_model->vals.mvar[expr_idx+1].val.i;
            //printf("Modeling var %s\n", unique_strings->vals.str[uqstr]);
            val = &args_model->vals.mvar[expr_idx+2];
            //printf("Value known: %d\n", val->flags & VALUE_KNOWN);
            mv = mv_add_var(uqstr, val->val);
            mv_set_type(mv, val->type, false); // derive type from value
            mv->flags = val->flags; // take over VALUE_KNOWN
            result = val->type.i;
            break;
        case SET:
        case ADD:
        case SUB:
            uqstr = args_model->vals.mvar[expr_idx+1].val.i;
            mv = mv_lookup(uqstr);
            mv->flags &= ~VALUE_KNOWN; // but we could still check if result is constant...
            result=mv->type.i;
            break;
        case BNOT:
        case LNOT:
            result=IntType;
            break;
    }

    // For now just take args and return unknown value
    args_model->len -= args_model->len-expr_idx;
    return result;
}

void register_base_prims() {
    int prim_group = add_primitive_group(base_prim_group_cb, model_base_prim_group_cb);
    add_primitive("bind", prim_group, BIND);
    PRIM_CALL = add_primitive("call", prim_group, CALL);
    add_primitive("args", prim_group, ARGS);
    add_primitive("define", prim_group, DEFINE);
    add_primitive("set", prim_group, SET);
    PRIM_RETURN = add_primitive("return", prim_group, RETURN);
    add_primitive("if", prim_group, IF);
    add_primitive("loop", prim_group, LOOP);
    add_primitive("print", prim_group, PRINT);
    add_primitive("ls", prim_group, LS);
    add_primitive("add", prim_group, ADD);
    add_primitive("sub", prim_group, SUB);
    add_primitive("$", prim_group, DOLLAR);
    add_primitive("~", prim_group, BNOT);
    add_primitive("!", prim_group, LNOT);
}
