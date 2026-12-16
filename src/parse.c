#include <stdlib.h>
#include <inttypes.h>

#include "../../alphabetti/src/tokenize.h"
#include "pasta.h"
#include "vars.h"
#include "model.h"
#include "ir.h"

// We provide our own char read functions, so that we can
// implement things like a memory buffer in the REPL.
int buf;
int line, col;
char * filename;

int read_char(FILE * infile) {
    if (buf != -1) {
        int result = buf;
        buf = -1;
        return result;
    }
    int result = fgetc(infile);
    if (result == '\n') { line++; col=0; } else col++;
    return result;
}

void unread_char(int ch) {
    buf = ch;
}

extern Array * vars_model;
extern Array * args_model;

char * parse_error;

int parse(FILE * file, int depth) {
    ParsedType pt;
    ParsedValue pv;

    //buf = -1; // reset read buffer on entry
    //parse_error = NULL;
 
    int argn=0;
    int exp_start = code->len;
    int vars_start = vars_model->len;

    intptr_t uqstr;
    char * str;

    // Start a new 'block' registry (also used for (potentially multi-part) subexprs)
    // We leave closing it to our caller. This allows them to reference what we parsed.
    // (And yes, maybe the caller should have opened this as well then, idk.)
    ir_block_open_sub();

    while (!parse_error && (pt = next_token(file, depth == 0 ? '\n' : EOF, &pv)) != PT_END) {

        switch(pt) {
            case PT_STR:
                if (argn == 0) {
                    mv_push_arg((Value) PRIM_RETURN, (Value) PrimitiveType);
                    ir_expr_append(PRIM_RETURN, (Value) PRIM_RETURN);
                    void_cmd(PRIM_RETURN); argn++;
                }
                uqstr = unique_string(pv.as_str);
                str = unique_strings->vals.str[uqstr];

                mv_push_arg((Value) str, (Value) StringType);
                ir_expr_append(STRB, (Value) uqstr);
                fit_cmd(STRB, uqstr);
                free(pv.as_str);
                argn++;
                break;
            case PT_CHR:
            case PT_INT:
                if (argn == 0) {
                    mv_push_arg((Value) PRIM_RETURN, (Value) PrimitiveType);
                    ir_expr_append(PRIM_RETURN, (Value) PRIM_RETURN);
                    void_cmd(PRIM_RETURN); argn++;
                }
                mv_push_arg((Value) pv.as_int, (Value) IntType);
                ir_expr_append(PUSHB, (Value) (Value) pv.as_int);
                fit_cmd(PUSHB, pv.as_int);
                argn++;
                break;
            case PT_LBL:
                if (argn == 0) {
                    mv_push_arg((Value) PRIM_RETURN, (Value) PrimitiveType);
                    ir_expr_append(PRIM_RETURN, (Value) PRIM_RETURN);
                    void_cmd(PRIM_RETURN); argn++;
                }
                uqstr = unique_string(pv.as_str);
                //str = unique_strings->vals.str[uqstr];
                mv_push_arg((Value) uqstr, (Value) LabelType);
                fit_cmd(LBLB, uqstr);
                ir_expr_append(LBLB, (Value) uqstr);
                free(pv.as_str);
                argn++;
                break;
            case PT_REF:
                Bytecode c = bytecode_for_primitive(pv.as_str); // returns 0 if no prim; TODO more efficient to just always get model with type
                if (c != 0) {
                    ir_expr_append(c, (Value)(intptr_t) c);
                    mv_push_arg((Value)(intptr_t) c, (Value) PrimitiveType);
                    void_cmd(c); // reference the primitive
                } else {
                    // not a primitive reference
                    ModelValue * mv = mv_lookup(unique_string(pv.as_str));
                    if (mv == NULL) { parse_error = "unknown reference"; break; }

                    if(argn==0) {
                        // if first arg is not a prim, prepend with one
                        mv_push_arg((Value)(intptr_t) PRIM_CALL, (Value) PrimitiveType);
                        ir_expr_append(PRIM_CALL, (Value)PRIM_CALL);
                        void_cmd(PRIM_CALL); argn++;
                    }

                    ModelValue * ref = mv_push_arg((Value)(intptr_t) mv->val.i, (Value) mv->type);
                    ref->flags = mv->flags; // TODO refine
                    ir_expr_append(REFB, (Value) pv.as_str);
                    fit_cmd(REFB, unique_string(pv.as_str)); // ref by name
                }

                free(pv.as_str);
                argn++;
                break;
            case PT_OPN:
                if(argn==0) {
                    // if first arg is not a prim, prepend with one (doesn't make sense for blocks though)
                    mv_push_arg((Value) PRIM_CALL, (Value) PrimitiveType);
                    ir_expr_append(PRIM_CALL, (Value) PRIM_CALL);
                    void_cmd(PRIM_CALL); argn++;
                }
                int bracket_start=code->len;
            	if (pv.as_char == '{') {
                    long_cmd(SKIP, 0); // reserve this space
            	}
                // Recurse to match brackets and start a fresh arg count
                int close = parse(file, depth+1);
                if (!((pv.as_char == '{' && close == '}') || ((pv.as_char == '(' && close == ')')) || (pv.as_char == close)))
                { parse_error = "bracket type mismatch"; continue; }
                    //printf("Bracket type mismatch: %c %c\n", pv.as_char, close);

                if (pv.as_char == '{') {
                    ir_expr_append(SKIP, (Value)(intptr_t) blk); // this is the parsed block that we kept active a little longer just for this
                    int here = code->len;
                    code->len = bracket_start;
                    long_cmd(SKIP, here-(bracket_start+4));
                    //printf("Telling to skip %d to %d\n", here-bracket_start, here);
                    code->len = here;
                } else {
                    // A bracketed expression gets its own block stuct too.
                    // This is "correct" because a) the expression is a lhs value
                    // and b) we happen to allow subexpr sequences: (foo bar; baz boo)
                    ir_expr_append(PUSH_RESULT, (Value)(intptr_t) blk); // this is the parsed subexpr that we kept active a little longer just for this
                }
                ir_block_close_sub(); // NOW we can return expression sequence admin to our own
                argn++;
                break;
            case PT_CLS:
                if (depth == 0) {
                    parse_error = "bracket mismatch";
                    continue;
                }

            	if (pv.as_char == '}') {
                    if (argn != 0) {
                        // close current expression
                        byte_cmd(EVAL, argn);
                        ir_block_add_current_expr(); // TODO do something with the result
                        mv_eval(argn, exp_start);
                    }
                    void_cmd(DONE);
                    vars_model->len = vars_start; // reset var stack model
                    mv_push_arg((Value)(intptr_t) 0, (Value) UndefinedType); // TODO get block result type from block (afterwards)
            	} else if (pv.as_char == ')') {
                    byte_cmd(EVAL, argn);
                    ir_block_add_current_expr(); // TODO do something with the result
                    intptr_t result_type = mv_eval(argn, exp_start);
                    void_cmd(PUSH_RESULT);
                    ModelValue * mv = mv_push_arg((Value)(intptr_t) 0, (Value) result_type);
                    mv->flags &= ~VALUE_KNOWN;
                }
                return pv.as_char;
                break;
            case PT_SEP:
                if (argn == 0) continue;
                byte_cmd(EVAL, argn);
                ir_block_add_current_expr(); // TODO do something with the result
                mv_eval(argn, exp_start);
                argn = 0;
                exp_start = code->len;
                break;
            case PT_REM:
                free(pv.as_str);
                break;
            case PT_END:
                break;
        }
    }

    if (parse_error) goto pe;

    if (argn > 0) {
        byte_cmd(EVAL, argn);
        ir_block_add_current_expr(); // TODO do something with the result
        mv_eval(argn, exp_start);
    }

pe:
    if (parse_error) { // TODO we might be nested in multiple parses here
        printf("Parse error: %s at %s:%d,%d\n", parse_error, filename, line, col);
        code->len = exp_start;
        vars_model->len = vars_start;
        args_model->len = 0;
        return 0;
    }


    return pv.as_int;
}
