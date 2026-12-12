#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "pasta.h"
#include "vars.h"

#define push_arg(n) argstack->vals.arg[argstack->len++] = n

#define fetch_next() code->vals.code[pc++]

intptr_t run_code(Array * ctx) {
    intptr_t result = 0;
    int n;

    uint8_t cmd = code->vals.code[pc++];
    while (cmd != DONE && pc <= code->len) {
        if (cmd < N_CMDS) {
            n = 0; // To aid the fall-throughs below
            switch(cmd) {
                // Big heap of overly clever fall-throughs:
                case PUSHW:
                    n += fetch_next() << 24;
                case PUSH3B:
                    n += fetch_next() << 16;
                case PUSH2B:
                    n += fetch_next() << 8;
                case PUSHB:
                    n += fetch_next();
                case PUSH0:
                    push_arg(n);
                    break;

                // Big heap of overly clever fall-throughs:
                case STRW:
                    n += fetch_next() << 24;
                case STR3B:
                    n += fetch_next() << 16;
                case STR2B:
                    n += fetch_next() << 8;
                case STRB:
                    n += fetch_next();
                    //printf("pushing unique string #%d as %s\n", n, unique_strings->vals.str[n]);
                    push_arg((intptr_t) unique_strings->vals.str[n]);
                    break;

                // Big heap of overly clever fall-throughs:
                case LBLW:
                    n += fetch_next() << 24;
                case LBL3B:
                    n += fetch_next() << 16;
                case LBL2B:
                    n += fetch_next() << 8;
                case LBLB:
                    n += fetch_next();
                    push_arg((intptr_t) n);
                    break;

                case PUSH1:
                    push_arg(1);
                    break;
                case PUSH_RESULT:
                    //printf("Pushing result %d\n", result);
                    push_arg(result);
                    break;
                case REFB:
                    push_arg(lookup(ctx, fetch_next())->value.i);
                    break;
                case SKIP:
                    // we now do little endian encoding to favour the above fall-throughs
                    n = fetch_next() << 16;
                    n |= fetch_next() << 8;
                    n |= fetch_next();
                    //printf("Skipping %d to %d\n", n, pc+n);
                    push_arg(pc);
                    pc += n;
                    break;
                case EVAL1:
                case EVAL2:
                case EVAL3:
                case EVAL4:
                case EVAL5:
                case EVAL6: // there's still room for an EVAL7 if we want
                    n = cmd & 0b111; // and fall through:
                case EVAL:
                    if (n == 0) n = fetch_next();
                    //printf("Eval'ing %d\n", n);
                    int expr_idx = argstack->len-n;
                    int prim = argstack->vals.arg[expr_idx];
                    result = prim_group_cb[prim >> 5](ctx, prim & 0b00011111, expr_idx);
                    //printf("Eval result: %d\n", result);
                    argstack->len = expr_idx; // reduce argstack after eval
                    break;
            }
        } else push_arg(cmd); // push idx not resolved pointer; this keeps argstack word size flexible
        cmd = code->vals.code[pc++];
    }

    // Only return the last return value from an expression sequence
    return result;
}
