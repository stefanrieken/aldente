#include <stdlib.h>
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

void print_node(IrNode * n) {
    printf("Parsed node: ");
    while (n != NULL) {
        if(n->type == STRB || n->type == LBLB || n->type == REFB) printf("%s ", unique_strings->vals.str[n->value.i]);
        else if(n->type == PUSHB) printf("%d ", n->value.i);
        else if(n->type == SKIP) printf(" {...} ");
        else if(n->type == PUSH_RESULT) printf(" (...) ");
        else if(n->type >= N_CMDS) printf("[prim %d] ", n->value.i);
        else printf("? %d ", n->type);
        if (n->next != 0) {
            n += n->next;
        } else n = NULL;
    }
    printf("\n");
}

IrNode * chain_blk_expr(IrBlock * blk, IrNode * blk_prev, IrNode * expr) {
    IrNode * expr_node = ir_node(SKIP, (Value)(intptr_t) expr);
    if (blk_prev == NULL) {blk->exprs = expr_node; }
    else { blk_prev->next = expr_node - blk_prev; }
    return expr_node; // new blk_prev
}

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

    // This should eventually replace the model arg stack.
    // For now it is just an exercise in filling out its form
    blk = ir_block_new(blk); // We even allow subexprs to be multi-statement..!
    IrNode * blk_prev = NULL;
    IrNode * exp = NULL, * prev = NULL;

    while (!parse_error && (pt = next_token(file, depth == 0 ? '\n' : EOF, &pv)) != PT_END) {

        switch(pt) {
            case PT_STR:
                if (argn == 0) {// parse_error = "not an expression (TODO inject return)"; break;  }
                    mv_push_arg((Value) PRIM_RETURN, (Value) PrimitiveType);
                    exp = ir_node(PRIM_RETURN, (Value) PRIM_RETURN); prev = exp;
                    void_cmd(PRIM_RETURN); argn++;
                }
                uqstr = unique_string(pv.as_str);
                str = unique_strings->vals.str[uqstr];

                mv_push_arg((Value) str, (Value) StringType);
                prev = ir_chain(prev, STRB, (Value) uqstr);
                fit_cmd(STRB, uqstr);
                free(pv.as_str);
                argn++;
                break;
            case PT_CHR:
            case PT_INT:
                if (argn == 0) { //parse_error = "not an expression (TODO inject return)"; break;  }
                    mv_push_arg((Value) PRIM_RETURN, (Value) PrimitiveType);
                    exp = ir_node(PRIM_RETURN, (Value) PRIM_RETURN); prev = exp;
                    void_cmd(PRIM_RETURN); argn++;
                }
                mv_push_arg((Value) pv.as_int, (Value) IntType);
                prev = ir_chain(prev, PUSHB, (Value) pv.as_int);
                fit_cmd(PUSHB, pv.as_int);
                argn++;
                break;
            case PT_LBL:
                if (argn == 0) {// parse_error = "not an expression (TODO inject return)"; break;  }
                    mv_push_arg((Value) PRIM_RETURN, (Value) PrimitiveType);
                    exp = ir_node(PRIM_RETURN, (Value) PRIM_RETURN); prev = exp;
                    void_cmd(PRIM_RETURN); argn++;
                }
                uqstr = unique_string(pv.as_str);
                //str = unique_strings->vals.str[uqstr];
                mv_push_arg((Value) uqstr, (Value) LabelType);
                fit_cmd(LBLB, uqstr);
                prev = ir_chain(prev, LBLB, (Value) uqstr);
                free(pv.as_str);
                argn++;
                break;
            case PT_REF:
                Bytecode c = bytecode_for_primitive(pv.as_str); // returns 0 if no prim; TODO more efficient to just always get model with type
                if (c != 0) {
                    exp = ir_node(c, (Value)(intptr_t) c); prev = exp;
                    mv_push_arg((Value)(intptr_t) c, (Value) PrimitiveType);
                    void_cmd(c); // reference the primitive
                } else {
                    // not a primitive reference
                    ModelValue * mv = mv_lookup(unique_string(pv.as_str));
                    if (mv == NULL) { parse_error = "unknown reference"; break; }

                    if(argn==0) {
                        // if first arg is not a prim, prepend with one
                        mv_push_arg((Value)(intptr_t) PRIM_CALL, (Value) PrimitiveType);
                        exp = ir_node(PRIM_CALL, (Value)PRIM_CALL); prev = exp;
                        void_cmd(PRIM_CALL); argn++;
                    }

                    ModelValue * ref = mv_push_arg((Value)(intptr_t) mv->val.i, (Value) mv->type);
                    ref->flags = mv->flags; // TODO refine
                    prev = ir_chain(prev, REFB, (Value) pv.as_str);
                    fit_cmd(REFB, unique_string(pv.as_str)); // ref by name
                }

                free(pv.as_str);
                argn++;
                break;
            case PT_OPN:
                if(argn==0) {
                    // if first arg is not a prim, prepend with one (doesn't make sense for blocks though)
                    mv_push_arg((Value) PRIM_CALL, (Value) PrimitiveType);
                    exp = ir_node(PRIM_CALL, (Value) PRIM_CALL); prev = exp;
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
                    prev = ir_chain(prev, SKIP, (Value)(intptr_t) blk);
                    int here = code->len;
                    code->len = bracket_start;
                    long_cmd(SKIP, here-(bracket_start+4));
                    //printf("Telling to skip %d to %d\n", here-bracket_start, here);
                    code->len = here;
                } else {
                    // A bracketed expression gets its own block stuct too.
                    // This is "correct" because a) the expression is a lhs value
                    // and b) we happen to allow subexpr sequences: (foo bar; baz boo)
                    prev = ir_chain(prev, PUSH_RESULT, (Value)(intptr_t) blk);
                }
                blk = blk->parent;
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
                        blk_prev = chain_blk_expr(blk, blk_prev, exp);
                        print_node(exp); exp = NULL; prev = NULL; // TODO do something with the result
                        mv_eval(argn, exp_start);
                    }
                    void_cmd(DONE);
                    vars_model->len = vars_start; // reset var stack model
                    mv_push_arg((Value)(intptr_t) 0, (Value) UndefinedType); // TODO get block result type from block (afterwards)
            	} else if (pv.as_char == ')') {
                    byte_cmd(EVAL, argn);
                    blk_prev = chain_blk_expr(blk, blk_prev, exp);
                    print_node(exp); exp = NULL; prev = NULL; // TODO do something with the result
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
                blk_prev = chain_blk_expr(blk, blk_prev, exp);
                print_node(exp); exp = NULL; prev = NULL; // TODO do something with the result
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
        blk_prev = chain_blk_expr(blk, blk_prev, exp);
        print_node(exp); exp = NULL; prev = NULL; // TODO do something with the result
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
