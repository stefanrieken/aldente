#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <inttypes.h>

#include "pasta.h"
#include "vars.h"
#include "model.h"

enum {
    LSL, LSR,
    OR, AND, XOR,
    LOR, LAND,
    MINUS, PLUS, REMAINDER, DIV, TIMES,
    LT, GT, LTE, GTE, EQ
};

intptr_t int_prim_group_cb(Array * ctx, Bytecode cmd, int expr_idx) {
    intptr_t result = 0;
    switch(cmd) {
        case LSL:
            result = argstack->vals.arg[expr_idx+1] << argstack->vals.arg[expr_idx+2];
            break;
        case LSR:
            result = argstack->vals.arg[expr_idx+1] >> argstack->vals.arg[expr_idx+2];
            break;
        case OR:
            for (int i=expr_idx+1;i<argstack->len; i++) {
                result |= argstack->vals.arg[i];
            }
            break;
        case AND:
            result = -1; // aka all ones
            for (int i=expr_idx+1;i<argstack->len; i++) {
                result &= argstack->vals.arg[i];
            }
            break;
        case XOR:
            for (int i=expr_idx+1;i<argstack->len; i++) {
                result ^= argstack->vals.arg[i];
            }
            break;
        case LOR:
            for (int i=expr_idx+1;i<argstack->len; i++) {
                result = result || argstack->vals.arg[i];
            }
            break;
        case LAND:
            result = 1;
            for (int i=expr_idx+1;i<argstack->len; i++) {
                result = result && argstack->vals.arg[i];
            }
            break;
        case MINUS:
            result = argstack->vals.arg[expr_idx+1];
            for (int i=expr_idx+2;i<argstack->len; i++) {
                result = result - argstack->vals.arg[i];
            }
            break;
        case PLUS:
            for (int i=expr_idx+1;i<argstack->len; i++) {
                result = result + argstack->vals.arg[i];
            }
            break;
        case REMAINDER:
            result = argstack->vals.arg[expr_idx+1] % argstack->vals.arg[expr_idx+2];
            break;
        case DIV:
            result = argstack->vals.arg[expr_idx+1] / argstack->vals.arg[expr_idx+2];
            break;
        case TIMES:
            result = 1;
            for (int i=expr_idx+1;i<argstack->len; i++) {
                result *= argstack->vals.arg[i];
            }
            break;
        case LT:
            result = argstack->vals.arg[expr_idx+1] < argstack->vals.arg[expr_idx+2];
            break;
        case GT:
            result = argstack->vals.arg[expr_idx+1] > argstack->vals.arg[expr_idx+2];
            break;
        case LTE:
            result = argstack->vals.arg[expr_idx+1] <= argstack->vals.arg[expr_idx+2];
            break;
        case GTE:
            result = argstack->vals.arg[expr_idx+1] >= argstack->vals.arg[expr_idx+2];
            break;
        case EQ:
            result = argstack->vals.arg[expr_idx+1] == argstack->vals.arg[expr_idx+2];
            break;
        break;
    }

    return result;
}

// Dry run integer calculations
extern Array * args_model;
intptr_t model_int_prim_group_cb(Array * vars_model, Bytecode cmd, int expr_idx, int expr_start) {
    for (int i = expr_idx+1; i < args_model->len; i++) {
        intptr_t type = args_model->vals.mvar[i].type.i;
        if (type != IntType) {
            // Pasta actually doesn't care too much about the first arg's Type.
            // TODO at least some of the integer functions must be very useful to index over pointers.
            // For now we just flex our compile time abilities and throw warnings all over the place.
            printf("Compile time warning: expected %" PRIdPTR " Int, got %" PRIdPTR " %s\n", IntType,
                    type, unique_strings->vals.str[vars_model->vals.mvar[type].name]);
        }
    }

    intptr_t result = (expr_idx+1 < args_model->len) ? args_model->vals.mvar[expr_idx+1].type.i : IntType; // insure against zero args

    // for now just unwind the index and return the first arg's Type.
    args_model->len -= args_model->len-expr_idx;
    return result;
}

void register_int_prims() {
    int prim_group = add_primitive_group(int_prim_group_cb, model_int_prim_group_cb);
    // In reverse order of precedence where possible (not that we use that)
    add_primitive("<<", prim_group, LSL);
    add_primitive(">>", prim_group, LSR);
    add_primitive("|", prim_group, OR);
    add_primitive("&", prim_group, AND);
    add_primitive("^", prim_group, XOR);
    add_primitive("||", prim_group, LOR);
    add_primitive("&&", prim_group, LAND);
    add_primitive("-", prim_group, MINUS);
    add_primitive("+", prim_group, PLUS);
    add_primitive("%", prim_group, REMAINDER);
    add_primitive("/", prim_group, DIV);
    add_primitive("*", prim_group, TIMES);
    add_primitive("<", prim_group, LT);
    add_primitive(">", prim_group, GT);
    add_primitive("<=", prim_group, LTE);
    add_primitive(">=", prim_group, GTE);
    add_primitive("=", prim_group, EQ);
}
