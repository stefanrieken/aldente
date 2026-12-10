
typedef enum ModelVarFlags {
    VALUE_KNOWN = 1,     // Distinguish e.g. between a zero and a null value. known == (temporal) const
    EXPLICIT_TYPE = 2,   // User-provided vs. derived type
    IS_ARG               // Mark arguments to allow type checking by model arg stack
} ModelVarFlags;

typedef struct ModelVariable {
    ModelVarFlags flags;
    Value type;          // In practice a pointer, so may be null for unknown
    Value val;           // Only valid if VALUE_KNOWN
    UniqueString name;    // Not used for ModelValues
} ModelVariable, ModelValue;

#define value_known(m) (m->flags & VALUE_KNOWN)
#define explicit_type(m) (m->flags & EXPLICIT_TYPE)

void init_models();
ModelVariable * mv_add_var(UniqueString name, Value val);
ModelValue * mv_set_type(ModelValue * mv, Value type, bool explicit);
ModelValue * mv_push_result(ModelValue * mv);
ModelValue * mv_push_arg(Value val, Value type);
intptr_t mv_eval(int n_args, int code_start);

ModelValue * mv_lookup(UniqueString name);
