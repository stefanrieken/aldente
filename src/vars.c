#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>

#include "pasta.h"
#include "vars.h"


int define(Array * ctx, UniqueString name, Value value) {
    if (ctx->len <= ctx->size) {
        ctx->size += 16;
        ctx->vals.var = realloc(ctx->vals.var, ctx->size * sizeof(Variable));
    }

    ctx->vals.var[ctx->len].name = name;
    ctx->vals.var[ctx->len].value = value;

    return ctx->len++;
}

// Easiest way to prevent null dereferences
Variable null_var = {0};

// by name
Variable * lookup(Array * ctx, UniqueString name) {
    for (int i=ctx->len-1; i>=0;i--) {
        if (ctx->vals.var[i].name == UQSTR_PARENT) {
            //printf("Following parent pointer from %d to %d, %s\n", i, ctx->vals.var[i].value.i, unique_strings->vals.str[ctx->vals.var[i].name]);
            i = ctx->vals.var[i].value.i;
        }
        else if(ctx->vals.var[i].name == name) return &ctx->vals.var[i];
    }
    printf("Var '%s' not found\n", unique_strings->vals.str[name]);
    return &null_var;
}
