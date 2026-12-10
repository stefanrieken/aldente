#include <stdbool.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>

#include "../../alphabetti/src/tokenize.h"
#include "pasta.h"
#include "vars.h"
#include "model.h"

// We expressly use both ModelValue and ModelVariable here,
// to make the point that a variable is a value with a name.
//
// In practice we use the same struct for both, ignoring the
// 'name' field where not applicable.

Array * vars_model;
Array * args_model;

void init_models() {
    vars_model = calloc(sizeof(Array), 1);
    args_model = calloc(sizeof(Array), 1);
}

// Sets name and value (always known in a `define` statement).
// Assume type to be Unknown & implicit.
// If more info can be derived, use mv_set_type()
ModelVariable * mv_add_var(UniqueString name, Value val) {
    vars_model->vals.mvar = realloc(vars_model->vals.mvar, sizeof(ModelVariable) * (++vars_model->len));
    ModelVariable * m = &(vars_model->vals.mvar[vars_model->len-1]);
    m->flags = VALUE_KNOWN; // always true in a 'define'
    m->type.i = 0;           // TODO default to type 'Unknown'
    m->val = val;
    m->name = name;

    return m;
}

// In practice only used on ModelVariables.
// Return value may be ignored.
ModelValue * mv_set_type(ModelValue * mv, Value type, bool explicit) {
    mv->type = type;
    if (explicit) mv->flags |= EXPLICIT_TYPE;
    else mv->flags &= ~EXPLICIT_TYPE;
    return mv;
}

// For the model arg stack, value can be unknown, but only from
// expressions whose signature we cannot track. In practice EVAL
// results will be put in a loose ModelValue, which may then be
// pushed in case of a sub-expression, via PUSH_RESULT.
//
// So for all other cases, both value and type are derivable.
// We have no interest in the 'explicit' flag here.
//
// - PUSH a literal : we know type from PUSH variant
// - SKIP a block   : type is Block (we do not yet support signature)
// - REF  a var     : model var supplies any type info (we don't care about 'derived')
// - EVAL an expr   : get type from model primitive, or Unknown (because no signatures)

ModelValue * mv_push_arg(Value val, Value type) {
    args_model->vals.mvar = realloc(args_model->vals.mvar, sizeof(ModelValue) * (++args_model->len));
    ModelValue * m = &(args_model->vals.mvar[args_model->len-1]);
    m->flags |= VALUE_KNOWN;
    m->val  = val;
    m->type = type;

    return m;
}

intptr_t mv_eval(int argn, int code_start) {
    //printf("In mv_eval\n");
    int start = args_model->len-argn;
    int prim = args_model->vals.mvar[start].val.i;
    return model_prim_group_cb[prim >> 5](vars_model, prim & 0b00011111, args_model->len-argn, code_start);
}

ModelValue * mv_lookup(UniqueString name) {
    for(int i = vars_model->len-1;i>=0;i--) {
        if(vars_model->vals.mvar[i].name == name) return &vars_model->vals.mvar[i];
        //else printf("%s is not %s\n", unique_strings->vals.str[vars_model->vals.mvar[i].name], unique_strings->vals.str[name]);
    }
    return NULL;
}
