#include <stdlib.h>
#include "../../alphabetti/src/tokenize.h"
#include "pasta.h"
#include "vars.h"
#include "model.h"

// We provide our own char read functions, so that we can
// implement things like a memory buffer in the REPL.
int buf;
int read_char(FILE * infile) {
    if (buf != -1) {
        int result = buf;
        buf = -1;
        return result;
    }
    return fgetc(infile);
}

void unread_char(int ch) {
    buf = ch;
}

extern Array * vars_model;

int parse(FILE * file, int depth) {
    ParsedType pt;
    ParsedValue pv;

    buf = -1; // reset read buffer on entry
 
    int argn=0;
    int exp_start = code->len;
    int vars_start = vars_model->len;

    int uqstr;
    char * str;

    while ((pt = next_token(file, depth == 0 ? '\n' : EOF, &pv)) != PT_END) {

        switch(pt) {
            case PT_STR:;
                uqstr = unique_string(pv.as_str);
                str = unique_strings->vals.str[uqstr];
                mv_push_arg((Value) str, (Value) StringType);

                fit_cmd(STRB, uqstr);
                free(pv.as_str);
                argn++;
                break;
            case PT_CHR:
            case PT_INT:
                mv_push_arg((Value) pv.as_int, (Value) IntType);
                fit_cmd(PUSHB, pv.as_int);
                argn++;
                break;
            case PT_LBL:
                uqstr = unique_string(pv.as_str);
                //str = unique_strings->vals.str[uqstr];
                mv_push_arg((Value) uqstr, (Value) StringType);

                fit_cmd(LBLB, uqstr);
                free(pv.as_str);
                argn++;
                break;
            case PT_REF:
                Bytecode c = bytecode_for_primitive(pv.as_str); // returns 0 if no prim; TODO more efficient to just always get model with type
                if (c != 0) {
                    mv_push_arg((Value) (int) c, (Value) PrimitiveType);
                    void_cmd(c); // reference the primitive
                } else {
                    // not a primitive reference
                    if(argn==0) {
                        mv_push_arg((Value) PRIM_CALL, (Value) PrimitiveType);
                        void_cmd(PRIM_CALL); argn++;
                    } // if first arg is not a prim, prepend with one
                    mv_push_arg((Value) 0, (Value) StringType); // TODO set value to unique_strings[n]
                    fit_cmd(REFB, unique_string(pv.as_str)); // ref by name
                }

                free(pv.as_str);
                argn++;
                break;
            case PT_OPN:;
                int bracket_start=code->len;
            	if (pv.as_char == '{') {
                    long_cmd(SKIP, 0); // reserve this space
            	}
                // Recurse to match brackets and start a fresh arg count
                int close = parse(file, depth+1);
                if (!((pv.as_char == '{' && close == '}') || ((pv.as_char == '(' && close == ')')) || (pv.as_char == close)))
                    printf("Bracket type mismatch: %c %c\n", pv.as_char, close);

                if (pv.as_char == '{') {
                    int here = code->len;
                    code->len = bracket_start;
                    long_cmd(SKIP, here-(bracket_start+4));
                    //printf("Telling to skip %d to %d\n", here-bracket_start, here);
                    code->len = here;
                }
                argn++;
                break;
            case PT_CLS:
            	if (pv.as_char == '}') {
                    printf("Finished parsing block with %d var defs\n", vars_model->len - vars_start);
                    vars_model->len = vars_start; // reset var stack model

                    if (argn != 0) byte_cmd(EVAL, argn);
                    void_cmd(DONE);
                    mv_push_arg((Value) 0, (Value) UndefinedType); // TODO get block result type from block (afterwards)
            	} else if (pv.as_char == ')') {
                    byte_cmd(EVAL, argn);
                    int result_type = mv_eval(argn, exp_start);
                    void_cmd(PUSH_RESULT);
                    ModelValue * mv = mv_push_arg((Value) 0, (Value) result_type);
                    mv->flags &= ~VALUE_KNOWN;
                }
                return pv.as_char;
                break;
            case PT_SEP:
                byte_cmd(EVAL, argn);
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

    if (argn > 0) {
        byte_cmd(EVAL, argn);
        mv_eval(argn, exp_start);
    }

    return pv.as_int;
}
