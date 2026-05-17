/*
 * File: codegen.c
 * Author: Kayvon Pajouyan
 * Purpose: MIPS assembly code generation from AST
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "codegen.h"
#include "tac.h"

typedef struct {
    Quad *code;
    char *place;
} CodeGenResult;

typedef struct VarOffset {
    char *name;
    int offset;
    struct VarOffset *next;
} VarOffset;

typedef struct GlobalVar {
    char *name;
    struct GlobalVar *next;
} GlobalVar;

static GlobalVar *global_vars = NULL;
static VarOffset *var_offsets = NULL;
static int next_local_offset = -4;
static int headers_emitted = 0;
static int label_counter = 0;

static void gen_func_def(void *func_ast);
static Quad *codeGen_stmt(void *stmt);
static CodeGenResult codeGen_expr(void *expr);
static void quads_to_mips(Quad *quad_list, char *func_name);
static void setup_param_offsets(void *func_ast);
static void allocate_storage(Quad *quad_list);
static int get_var_offset(char *name);
static void clear_offsets(void);

static int new_label(void) {
    return label_counter++;
}

static char *newtemp(void) {
    return new_temp_name();
}

static Quad *newinstr(TACOpcode op, Operand src1, Operand src2, Operand dest) {
    return make_quad(op, dest, src1, src2);
}

static int is_global(char *name) {
    GlobalVar *curr = global_vars;
    while (curr) {
        if (strcmp(curr->name, name) == 0) return 1;
        curr = curr->next;
    }
    return 0;
}

void register_global_var(char *name) {
    GlobalVar *curr = global_vars;
    while (curr) {
        if (strcmp(curr->name, name) == 0) return;
        curr = curr->next;
    }
    
    GlobalVar *gvar = malloc(sizeof(GlobalVar));
    gvar->name = strdup(name);
    gvar->next = global_vars;
    global_vars = gvar;
}

static int get_var_offset(char *name) {
    VarOffset *curr = var_offsets;
    while (curr) {
        if (strcmp(curr->name, name) == 0) {
            return curr->offset;
        }
        curr = curr->next;
    }
    
    VarOffset *vo = malloc(sizeof(VarOffset));
    vo->name = strdup(name);
    vo->offset = next_local_offset;
    vo->next = var_offsets;
    var_offsets = vo;
    next_local_offset -= 4;
    return vo->offset;
}

static void clear_offsets(void) {
    VarOffset *curr = var_offsets;
    while (curr) {
        VarOffset *tmp = curr;
        curr = curr->next;
        free(tmp->name);
        free(tmp);
    }
    var_offsets = NULL;
    next_local_offset = -4;
}

static void emit_headers(void) {
    if (headers_emitted) return;
    headers_emitted = 1;
    
    printf(".align 2\n");
    printf(".data\n");
    
    GlobalVar *curr = global_vars;
    while (curr) {
        printf("_%s: .space 4\n", curr->name);
        curr = curr->next;
    }
    
    printf("_nl: .asciiz \"\\n\"\n\n");
    printf(".align 2\n\n");
    printf(".text\n");
    
    printf("_println:\n");
    printf("    li $v0, 1\n");
    printf("    lw $a0, 0($sp)\n");
    printf("    syscall\n");
    printf("    li $v0, 4\n");
    printf("    la $a0, _nl\n");
    printf("    syscall\n");
    printf("    jr $ra\n\n");
    
    printf(".globl main\n");
    printf("main:\n");
    printf("    jal _main\n");
    printf("    li $v0, 10\n");
    printf("    syscall\n\n");
}

void emit_assembly_headers(void) {
    emit_headers();
}

void generate_code(void *func_ast) {
    if (!func_ast) return;
    gen_func_def(func_ast);
}

static void gen_func_def(void *func_ast) {
    char *func_name = func_def_name(func_ast);
    void *body = func_def_body(func_ast);
    
    clear_offsets();
    setup_param_offsets(func_ast);

    Quad *body_code = codeGen_stmt(body);
    
    allocate_storage(body_code);
    quads_to_mips(body_code, func_name);
    
    free_quad_list(body_code);
}

static void setup_param_offsets(void *func_ast) {
    int nargs = func_def_nargs(func_ast);
    
    for (int i = 1; i <= nargs; i++) {
        char *argname = func_def_argname(func_ast, i);
        VarOffset *vo = malloc(sizeof(VarOffset));
        vo->name = strdup(argname);
        vo->offset = 4 * i + 4;
        vo->next = var_offsets;
        var_offsets = vo;
    }
}

static void allocate_storage(Quad *quad_list) {
    Quad *curr = quad_list;
    
    while (curr) {
        if (curr->dest.operand_type == OP_NAME && curr->dest.val.name) {
            if (!is_global(curr->dest.val.name)) {
                get_var_offset(curr->dest.val.name);
            }
        }
        
        if (curr->arg1.operand_type == OP_NAME && curr->arg1.val.name) {
            if (!is_global(curr->arg1.val.name)) {
                get_var_offset(curr->arg1.val.name);
            }
        }
        
        if (curr->arg2.operand_type == OP_NAME && curr->arg2.val.name) {
            if (!is_global(curr->arg2.val.name)) {
                get_var_offset(curr->arg2.val.name);
            }
        }
        
        curr = curr->next;
    }
}

static Quad *codeGen_stmt(void *stmt) {
    if (!stmt) return NULL;
    
    NodeType ntype = ast_node_type(stmt);
    
    switch (ntype) {
        case STMT_LIST: {
            void *head = stmt_list_head(stmt);
            void *rest = stmt_list_rest(stmt);
            Quad *head_code = codeGen_stmt(head);
            Quad *rest_code = codeGen_stmt(rest);
            return append_quad(head_code, rest_code);
        }
        
        case ASSG: {
            char *lhs = stmt_assg_lhs(stmt);
            void *rhs = stmt_assg_rhs(stmt);
            
            CodeGenResult rhs_result = codeGen_expr(rhs);
            
            Operand lhs_op = make_name_operand(lhs);
            Operand rhs_op = make_name_operand(rhs_result.place);
            Quad *assg = newinstr(TAC_COPY, rhs_op, make_null_operand(), lhs_op);
            
            return append_quad(rhs_result.code, assg);
        }
        
        case IF: {
            void *condition = stmt_if_expr(stmt);
            void *then_part = stmt_if_then(stmt);
            void *else_part = stmt_if_else(stmt);
            
            int else_label = new_label();
            int end_label = new_label();
            
            NodeType cond_type = ast_node_type(condition);
            
            if (cond_type == LE || cond_type == LT || cond_type == GE || 
                cond_type == GT || cond_type == EQ || cond_type == NE) {
                void *left_operand = expr_operand_1(condition);
                void *right_operand = expr_operand_2(condition);
                
                CodeGenResult left = codeGen_expr(left_operand);
                CodeGenResult right = codeGen_expr(right_operand);
                
                Quad *code = append_quad(left.code, right.code);
                
                TACOpcode jump_op;
                switch(cond_type) {
                    case LE: jump_op = TAC_IF_GT; break;
                    case LT: jump_op = TAC_IF_GE; break;
                    case GE: jump_op = TAC_IF_LT; break;
                    case GT: jump_op = TAC_IF_LE; break;
                    case EQ: jump_op = TAC_IF_NE; break;
                    case NE: jump_op = TAC_IF_EQ; break;
                    default: jump_op = TAC_IF_EQ; break;
                }
                
                Operand label_op = make_intconst_operand(else_label);
                Operand left_op = make_name_operand(left.place);
                Operand right_op = make_name_operand(right.place);
                Quad *cond_jump = make_quad(jump_op, label_op, left_op, right_op);
                code = append_quad(code, cond_jump);              
                Quad *then_code = codeGen_stmt(then_part);
                code = append_quad(code, then_code);              
                Operand end_op = make_intconst_operand(end_label);
                Quad *goto_end = make_quad(TAC_GOTO, end_op, make_null_operand(), make_null_operand());
                code = append_quad(code, goto_end);        
                Operand else_op = make_intconst_operand(else_label);
                Quad *else_lbl = make_quad(TAC_LABEL, else_op, make_null_operand(), make_null_operand());
                code = append_quad(code, else_lbl);
                
                if (else_part) {
                    Quad *else_code = codeGen_stmt(else_part);
                    code = append_quad(code, else_code);
                }
                
                Operand end_label_op = make_intconst_operand(end_label);
                Quad *end_lbl = make_quad(TAC_LABEL, end_label_op, make_null_operand(), make_null_operand());
                code = append_quad(code, end_lbl);
                
                return code;
            } else {
                CodeGenResult cond_result = codeGen_expr(condition);
                Quad *code = cond_result.code;           
                Operand cond_op = make_name_operand(cond_result.place);
                Operand zero_op = make_intconst_operand(0);
                Operand else_op = make_intconst_operand(else_label);
                Quad *cond_jump = make_quad(TAC_IF_EQ, else_op, cond_op, zero_op);
                code = append_quad(code, cond_jump);            
                Quad *then_code = codeGen_stmt(then_part);
                code = append_quad(code, then_code);            
                Operand end_op = make_intconst_operand(end_label);
                Quad *goto_end = make_quad(TAC_GOTO, end_op, make_null_operand(), make_null_operand());
                code = append_quad(code, goto_end);               
                Quad *else_lbl = make_quad(TAC_LABEL, else_op, make_null_operand(), make_null_operand());
                code = append_quad(code, else_lbl);
                
                if (else_part) {
                    Quad *else_code = codeGen_stmt(else_part);
                    code = append_quad(code, else_code);
                }
                
                Quad *end_lbl = make_quad(TAC_LABEL, end_op, make_null_operand(), make_null_operand());
                code = append_quad(code, end_lbl);
                
                return code;
            }
        }
        
        case WHILE: {
            void *condition = stmt_while_expr(stmt);
            void *body = stmt_while_body(stmt);
            
            int start_label = new_label();
            int end_label = new_label();
            
            Quad *code = NULL;
            
            Operand start_op = make_intconst_operand(start_label);
            Quad *start_lbl = make_quad(TAC_LABEL, start_op, make_null_operand(), make_null_operand());
            code = append_quad(code, start_lbl);
            
            NodeType cond_type = ast_node_type(condition);
            
            if (cond_type == LE || cond_type == LT || cond_type == GE || 
                cond_type == GT || cond_type == EQ || cond_type == NE) {
                
                void *left_operand = expr_operand_1(condition);
                void *right_operand = expr_operand_2(condition);
                
                CodeGenResult left = codeGen_expr(left_operand);
                CodeGenResult right = codeGen_expr(right_operand);            
                code = append_quad(code, left.code);
                code = append_quad(code, right.code);
                
                TACOpcode jump_op;
                switch(cond_type) {
                    case LE: jump_op = TAC_IF_GT; break;
                    case LT: jump_op = TAC_IF_GE; break;
                    case GE: jump_op = TAC_IF_LT; break;
                    case GT: jump_op = TAC_IF_LE; break;
                    case EQ: jump_op = TAC_IF_NE; break;
                    case NE: jump_op = TAC_IF_EQ; break;
                    default: jump_op = TAC_IF_EQ; break;
                }
                
                Operand end_op = make_intconst_operand(end_label);
                Operand left_op = make_name_operand(left.place);
                Operand right_op = make_name_operand(right.place);
                Quad *cond_jump = make_quad(jump_op, end_op, left_op, right_op);
                code = append_quad(code, cond_jump);                
                Quad *body_code = codeGen_stmt(body);
                code = append_quad(code, body_code);               
                Quad *goto_start = make_quad(TAC_GOTO, start_op, make_null_operand(), make_null_operand());
                code = append_quad(code, goto_start);               
                Quad *end_lbl = make_quad(TAC_LABEL, end_op, make_null_operand(), make_null_operand());
                code = append_quad(code, end_lbl);
                
                return code;
            } else {
                CodeGenResult cond_result = codeGen_expr(condition);
                code = append_quad(code, cond_result.code);
                Operand cond_op = make_name_operand(cond_result.place);
                Operand zero_op = make_intconst_operand(0);
                Operand end_op = make_intconst_operand(end_label);
                Quad *cond_jump = make_quad(TAC_IF_EQ, end_op, cond_op, zero_op);
                code = append_quad(code, cond_jump);          
                Quad *body_code = codeGen_stmt(body);
                code = append_quad(code, body_code);               
                Quad *goto_start = make_quad(TAC_GOTO, start_op, make_null_operand(), make_null_operand());
                code = append_quad(code, goto_start);               
                Quad *end_lbl = make_quad(TAC_LABEL, end_op, make_null_operand(), make_null_operand());
                code = append_quad(code, end_lbl);
                
                return code;
            }
        }

        case RETURN: {
            void *expr = stmt_return_expr(stmt);
            Quad *code = NULL;
            
            if (expr) {
                CodeGenResult result = codeGen_expr(expr);
                code = result.code;
                
                Operand val_op = make_name_operand(result.place);
                Quad *set_ret = newinstr(TAC_SET_RETVAL, val_op, 
                                        make_null_operand(), make_null_operand());
                code = append_quad(code, set_ret);
            }
            
            Quad *ret = newinstr(TAC_RETURN, make_null_operand(), 
                                make_null_operand(), make_null_operand());
            code = append_quad(code, ret);
            
            return code;
        }
        
        case FUNC_CALL: {
            char *callee = func_call_callee(stmt);
            void *args = func_call_args(stmt);
            
            Quad *call_code = NULL;
            int arg_count = 0;
            
            void *arg_list = args;
            CodeGenResult *arg_results = NULL;
            int capacity = 4;
            arg_results = malloc(capacity * sizeof(CodeGenResult));
            
            while (arg_list) {
                void *arg_expr = expr_list_head(arg_list);
                
                if (arg_count >= capacity) {
                    capacity *= 2;
                    arg_results = realloc(arg_results, capacity * sizeof(CodeGenResult));
                }
                
                arg_results[arg_count] = codeGen_expr(arg_expr);
                arg_count++;
                arg_list = expr_list_rest(arg_list);
            }
            
            for (int i = 0; i < arg_count; i++) {
                call_code = append_quad(call_code, arg_results[i].code);
            }

            for (int i = arg_count - 1; i >= 0; i--) {
                Operand arg_op = make_name_operand(arg_results[i].place);
                Quad *param = newinstr(TAC_PARAM, arg_op, make_null_operand(), 
                                    make_null_operand());
                call_code = append_quad(call_code, param);
            }
                        
            free(arg_results);
            
            Operand callee_op = make_name_operand(callee);
            Quad *call = newinstr(TAC_CALL, callee_op, make_null_operand(), 
                                make_null_operand());
            call->nargs = arg_count;
            call_code = append_quad(call_code, call);
            
            return call_code;
        }
        
        default:
            return NULL;
    }
}

static CodeGenResult codeGen_expr(void *expr) {
    CodeGenResult result = {NULL, NULL};
    
    if (!expr) return result;
    
    NodeType ntype = ast_node_type(expr);
    
    switch (ntype) {
        case IDENTIFIER: {
            char *name = expr_id_name(expr);
            result.place = strdup(name);
            result.code = NULL;
            break;
        }
        
        case INTCONST: {
            int val = expr_intconst_val(expr);
            char *tmp = newtemp();
            
            Operand tmp_op = make_name_operand(tmp);
            Operand const_op = make_intconst_operand(val);
            Quad *load = newinstr(TAC_COPY, const_op, make_null_operand(), tmp_op);
            
            result.place = tmp;
            result.code = load;
            break;
        }

        case FUNC_CALL: {
            char *callee = func_call_callee(expr);
            void *args = func_call_args(expr);
            
            Quad *call_code = NULL;
            int arg_count = 0;
            
            void *arg_list = args;
            CodeGenResult *arg_results = NULL;
            int capacity = 4;
            arg_results = malloc(capacity * sizeof(CodeGenResult));
            
            while (arg_list) {
                void *arg_expr = expr_list_head(arg_list);
                
                if (arg_count >= capacity) {
                    capacity *= 2;
                    arg_results = realloc(arg_results, capacity * sizeof(CodeGenResult));
                }
                
                arg_results[arg_count] = codeGen_expr(arg_expr);
                arg_count++;
                arg_list = expr_list_rest(arg_list);
            }
            
            for (int i = 0; i < arg_count; i++) {
                call_code = append_quad(call_code, arg_results[i].code);
            }

            for (int i = arg_count - 1; i >= 0; i--) {
                Operand arg_op = make_name_operand(arg_results[i].place);
                Quad *param = newinstr(TAC_PARAM, arg_op, make_null_operand(), 
                                    make_null_operand());
                call_code = append_quad(call_code, param);
            }
            
            free(arg_results);
            
            Operand callee_op = make_name_operand(callee);
            Quad *call = newinstr(TAC_CALL, callee_op, make_null_operand(), 
                                make_null_operand());
            call->nargs = arg_count;
            call_code = append_quad(call_code, call);
            
            char *tmp = newtemp();
            Operand tmp_op = make_name_operand(tmp);
            Quad *get_ret = newinstr(TAC_GET_RETVAL, make_null_operand(), 
                                    make_null_operand(), tmp_op);
            call_code = append_quad(call_code, get_ret);
            
            result.place = tmp;
            result.code = call_code;
            break;
        }
        
        case ADD:
        case SUB:
        case MUL:
        case DIV: {
            void *op1 = expr_operand_1(expr);
            void *op2 = expr_operand_2(expr);

            CodeGenResult left = codeGen_expr(op1);
            CodeGenResult right = codeGen_expr(op2);

            char *tmp = newtemp();

            TACOpcode op = (ntype == ADD) ? TAC_ADD :
                          (ntype == SUB) ? TAC_SUB :
                          (ntype == MUL) ? TAC_MUL : TAC_DIV;
            Operand tmp_op = make_name_operand(tmp);
            Operand left_op = make_name_operand(left.place);
            Operand right_op = make_name_operand(right.place);
            Quad *binop = newinstr(op, left_op, right_op, tmp_op);
            result.code = append_quad(left.code, right.code);
            result.code = append_quad(result.code, binop);
            result.place = tmp;
            break;
        }
        
        case UMINUS: {
            void *operand = expr_operand_1(expr);
            
            CodeGenResult operand_result = codeGen_expr(operand);
            
            char *tmp = newtemp();
            
            Operand tmp_op = make_name_operand(tmp);
            Operand operand_op = make_name_operand(operand_result.place);
            Operand zero_op = make_intconst_operand(0);
            
            Quad *uminus_instr = newinstr(TAC_SUB, zero_op, operand_op, tmp_op);
            
            result.code = append_quad(operand_result.code, uminus_instr);
            result.place = tmp;
            break;
        }

        case EQ:
        case NE:
        case LE:
        case LT:
        case GE:
        case GT: {
            void *op1 = expr_operand_1(expr);
            void *op2 = expr_operand_2(expr);
            
            CodeGenResult left = codeGen_expr(op1);
            CodeGenResult right = codeGen_expr(op2);
            
            result.code = append_quad(left.code, right.code);
            
            int true_label = new_label();
            int end_label = new_label();
            
            char *tmp = newtemp();
            
            TACOpcode jump_op;
            switch(ntype) {
                case LE: jump_op = TAC_IF_LE; break;
                case LT: jump_op = TAC_IF_LT; break;
                case GE: jump_op = TAC_IF_GE; break;
                case GT: jump_op = TAC_IF_GT; break;
                case EQ: jump_op = TAC_IF_EQ; break;
                case NE: jump_op = TAC_IF_NE; break;
                default: jump_op = TAC_IF_EQ; break;
            }
            
            Operand true_lbl = make_intconst_operand(true_label);
            Operand left_op = make_name_operand(left.place);
            Operand right_op = make_name_operand(right.place);
            Quad *cond_jump = make_quad(jump_op, true_lbl, left_op, right_op);
            result.code = append_quad(result.code, cond_jump);
            
            Operand tmp_op = make_name_operand(tmp);
            Operand zero_op = make_intconst_operand(0);
            Quad *set_false = newinstr(TAC_COPY, zero_op, make_null_operand(), tmp_op);
            result.code = append_quad(result.code, set_false);           
            Operand end_lbl = make_intconst_operand(end_label);
            Quad *goto_end = make_quad(TAC_GOTO, end_lbl, make_null_operand(), make_null_operand());
            result.code = append_quad(result.code, goto_end);            
            Quad *true_label_quad = make_quad(TAC_LABEL, true_lbl, make_null_operand(), make_null_operand());
            result.code = append_quad(result.code, true_label_quad);            
            Operand one_op = make_intconst_operand(1);
            Quad *set_true = newinstr(TAC_COPY, one_op, make_null_operand(), tmp_op);
            result.code = append_quad(result.code, set_true);
            Quad *end_label_quad = make_quad(TAC_LABEL, end_lbl, make_null_operand(), make_null_operand());
            result.code = append_quad(result.code, end_label_quad);
            
            result.place = tmp;
            break;
        }

        case AND: {
            void *op1 = expr_operand_1(expr);
            void *op2 = expr_operand_2(expr);
            
            int false_label = new_label();
            int end_label = new_label();
            
            CodeGenResult left = codeGen_expr(op1);            
            Operand left_op = make_name_operand(left.place);
            Operand zero_op = make_intconst_operand(0);
            Operand false_lbl = make_intconst_operand(false_label);
            Quad *test_left = make_quad(TAC_IF_EQ, false_lbl, left_op, zero_op);            
            result.code = append_quad(left.code, test_left);          
            CodeGenResult right = codeGen_expr(op2);
            result.code = append_quad(result.code, right.code);
            
            char *tmp = newtemp();
            Operand tmp_op = make_name_operand(tmp);
            Operand right_op = make_name_operand(right.place);            
            Quad *assign_right = newinstr(TAC_COPY, right_op, make_null_operand(), tmp_op);
            result.code = append_quad(result.code, assign_right);            
            Operand end_lbl = make_intconst_operand(end_label);
            Quad *goto_end = make_quad(TAC_GOTO, end_lbl, make_null_operand(), make_null_operand());
            result.code = append_quad(result.code, goto_end);           
            Quad *false_label_quad = make_quad(TAC_LABEL, false_lbl, make_null_operand(), make_null_operand());
            result.code = append_quad(result.code, false_label_quad);            
            Quad *assign_false = newinstr(TAC_COPY, zero_op, make_null_operand(), tmp_op);
            result.code = append_quad(result.code, assign_false);            
            Quad *end_label_quad = make_quad(TAC_LABEL, end_lbl, make_null_operand(), make_null_operand());
            result.code = append_quad(result.code, end_label_quad);
            
            result.place = tmp;
            break;
        }

        case OR: {
            void *op1 = expr_operand_1(expr);
            void *op2 = expr_operand_2(expr);
            
            int true_label = new_label();
            int end_label = new_label();
            
            CodeGenResult left = codeGen_expr(op1);          
            Operand left_op = make_name_operand(left.place);
            Operand zero_op = make_intconst_operand(0);
            Operand true_lbl = make_intconst_operand(true_label);
            Quad *test_left = make_quad(TAC_IF_NE, true_lbl, left_op, zero_op);           
            result.code = append_quad(left.code, test_left);          
            CodeGenResult right = codeGen_expr(op2);
            result.code = append_quad(result.code, right.code);
            
            char *tmp = newtemp();
            Operand tmp_op = make_name_operand(tmp);
            Operand right_op = make_name_operand(right.place);            
            Quad *assign_right = newinstr(TAC_COPY, right_op, make_null_operand(), tmp_op);
            result.code = append_quad(result.code, assign_right);           
            Operand end_lbl = make_intconst_operand(end_label);
            Quad *goto_end = make_quad(TAC_GOTO, end_lbl, make_null_operand(), make_null_operand());
            result.code = append_quad(result.code, goto_end);           
            Quad *true_label_quad = make_quad(TAC_LABEL, true_lbl, make_null_operand(), make_null_operand());
            result.code = append_quad(result.code, true_label_quad);    
            Operand one_op = make_intconst_operand(1);
            Quad *assign_true = newinstr(TAC_COPY, one_op, make_null_operand(), tmp_op);
            result.code = append_quad(result.code, assign_true);      
            Quad *end_label_quad = make_quad(TAC_LABEL, end_lbl, make_null_operand(), make_null_operand());
            result.code = append_quad(result.code, end_label_quad);
            
            result.place = tmp;
            break;
        }
        
        default:
            break;
    }
    
    return result;
}

static int is_local(char *name) {
    VarOffset *curr = var_offsets;
    while (curr) {
        if (strcmp(curr->name, name) == 0) return 1;
        curr = curr->next;
    }
    return 0;
}

static void quads_to_mips(Quad *quad_list, char *func_name) {
    int frame_size = -next_local_offset - 4;
    printf("_%s:\n", func_name);
    printf("    la $sp, -8($sp)       # allocate space for old $fp and $ra\n");
    printf("    sw $fp, 4($sp)        # save old $fp\n");
    printf("    sw $ra, 0($sp)        # save return address\n");
    printf("    la $fp, 0($sp)        # set up frame pointer\n");
    
    if (frame_size > 0) {
        printf("    la $sp, -%d($sp)      # allocate stack frame: n = space for locals/temps, in bytes\n\n", frame_size);
    } else {
        printf("    # no local variables\n\n");
    }
    
    Quad *curr = quad_list;
    int param_bytes = 0;
    
    while (curr) {
        switch (curr->op) {
            case TAC_LABEL: {
                printf("L%d:\n", curr->dest.val.iconst);
                break;
            }
            
            case TAC_GOTO: {
                printf("    j L%d\n", curr->dest.val.iconst);
                break;
            }
            
            case TAC_IF_LE:
            case TAC_IF_LT:
            case TAC_IF_GE:
            case TAC_IF_GT:
            case TAC_IF_EQ:
            case TAC_IF_NE: {
                if (curr->arg1.operand_type == OP_INTCONST) {
                    printf("    li $t1, %d\n", curr->arg1.val.iconst);
                } else if (curr->arg1.val.name) {
                    if (is_local(curr->arg1.val.name)) {
                        int offset = get_var_offset(curr->arg1.val.name);
                        printf("    lw $t1, %d($fp)\n", offset);
                    } else if (is_global(curr->arg1.val.name)) {
                        printf("    lw $t1, _%s\n", curr->arg1.val.name);
                    }
                }
                
                if (curr->arg2.operand_type == OP_INTCONST) {
                    printf("    li $t2, %d\n", curr->arg2.val.iconst);
                } else if (curr->arg2.val.name) {
                    if (is_local(curr->arg2.val.name)) {
                        int offset = get_var_offset(curr->arg2.val.name);
                        printf("    lw $t2, %d($fp)\n", offset);
                    } else if (is_global(curr->arg2.val.name)) {
                        printf("    lw $t2, _%s\n", curr->arg2.val.name);
                    }
                }
                
                char *branch_inst = "";
                switch (curr->op) {
                    case TAC_IF_LE: branch_inst = "ble"; break;
                    case TAC_IF_LT: branch_inst = "blt"; break;
                    case TAC_IF_GE: branch_inst = "bge"; break;
                    case TAC_IF_GT: branch_inst = "bgt"; break;
                    case TAC_IF_EQ: branch_inst = "beq"; break;
                    case TAC_IF_NE: branch_inst = "bne"; break;
                    default: branch_inst = ""; break;
                }
                printf("    %s $t1, $t2, L%d\n", branch_inst, curr->dest.val.iconst);
                break;
            }
            
            case TAC_COPY: {
                if (curr->arg1.operand_type == OP_INTCONST) {
                    printf("    li $t0, %d\n", curr->arg1.val.iconst);
                } else if (curr->arg1.val.name) {
                    if (is_local(curr->arg1.val.name)) {
                        int offset = get_var_offset(curr->arg1.val.name);
                        printf("    lw $t0, %d($fp)\n", offset);
                    } else if (is_global(curr->arg1.val.name)) {
                        printf("    lw $t0, _%s\n", curr->arg1.val.name);
                    }
                }

                if (curr->dest.val.name) {
                    if (is_local(curr->dest.val.name)) {
                        int offset = get_var_offset(curr->dest.val.name);
                        printf("    sw $t0, %d($fp)\n", offset);
                    } else if (is_global(curr->dest.val.name)) {
                        printf("    sw $t0, _%s\n", curr->dest.val.name);
                    }
                }
                break;
            }
            
            case TAC_ADD:
            case TAC_SUB:
            case TAC_MUL:
            case TAC_DIV: {
                if (curr->arg1.operand_type == OP_INTCONST) {
                    printf("    li $t1, %d\n", curr->arg1.val.iconst);
                } else if (curr->arg1.val.name) {
                    if (is_local(curr->arg1.val.name)) {
                        int offset = get_var_offset(curr->arg1.val.name);
                        printf("    lw $t1, %d($fp)\n", offset);
                    } else if (is_global(curr->arg1.val.name)) {
                        printf("    lw $t1, _%s\n", curr->arg1.val.name);
                    }
                }
                
                if (curr->arg2.operand_type == OP_INTCONST) {
                    printf("    li $t2, %d\n", curr->arg2.val.iconst);
                } else if (curr->arg2.val.name) {
                    if (is_local(curr->arg2.val.name)) {
                        int offset = get_var_offset(curr->arg2.val.name);
                        printf("    lw $t2, %d($fp)\n", offset);
                    } else if (is_global(curr->arg2.val.name)) {
                        printf("    lw $t2, _%s\n", curr->arg2.val.name);
                    }
                }

                if (curr->op == TAC_ADD) {
                    printf("    add $t0, $t1, $t2\n");
                } else if (curr->op == TAC_SUB) {
                    printf("    sub $t0, $t1, $t2\n");
                } else if (curr->op == TAC_MUL) {
                    printf("    mul $t0, $t1, $t2\n");
                } else {
                    printf("    div $t0, $t1, $t2\n");
                }

                if (curr->dest.val.name) {
                    if (is_local(curr->dest.val.name)) {
                        int offset = get_var_offset(curr->dest.val.name);
                        printf("    sw $t0, %d($fp)\n", offset);
                    } else if (is_global(curr->dest.val.name)) {
                        printf("    sw $t0, _%s\n", curr->dest.val.name);
                    }
                }
                break;
            }
            
            case TAC_PARAM: {
                if (curr->arg1.operand_type == OP_INTCONST) {
                    printf("    li $t0, %d\n", curr->arg1.val.iconst);
                } else if (curr->arg1.val.name) {
                    if (is_local(curr->arg1.val.name)) {
                        int offset = get_var_offset(curr->arg1.val.name);
                        printf("    lw $t0, %d($fp)\n", offset);
                    } else if (is_global(curr->arg1.val.name)) {
                        printf("    lw $t0, _%s\n", curr->arg1.val.name);
                    }
                }
                printf("    la $sp, -4($sp)\n");
                printf("    sw $t0, 0($sp)\n");
                param_bytes += 4;
                break;
            }
            
            case TAC_CALL: {
                if (curr->arg1.val.name) {
                    printf("    jal _%s\n", curr->arg1.val.name);
                }
                
                if (param_bytes > 0) {
                    printf("    la $sp, %d($sp)\n", param_bytes);
                    param_bytes = 0;
                }
                break;
            }
            
            case TAC_SET_RETVAL: {
                if (curr->arg1.operand_type == OP_INTCONST) {
                    printf("    li $v0, %d\n", curr->arg1.val.iconst);
                } else if (curr->arg1.val.name) {
                    if (is_local(curr->arg1.val.name)) {
                        int offset = get_var_offset(curr->arg1.val.name);
                        printf("    lw $v0, %d($fp)\n", offset);
                    } else if (is_global(curr->arg1.val.name)) {
                        printf("    lw $v0, _%s\n", curr->arg1.val.name);
                    }
                }
                break;
            }
            
            case TAC_GET_RETVAL: {
                if (curr->dest.val.name) {
                    if (is_local(curr->dest.val.name)) {
                        int offset = get_var_offset(curr->dest.val.name);
                        printf("    sw $v0, %d($fp)\n", offset);
                    } else if (is_global(curr->dest.val.name)) {
                        printf("    sw $v0, _%s\n", curr->dest.val.name);
                    }
                }
                break;
            }
            case TAC_RETURN: {
                printf("    la $sp, 0($fp)        # deallocate locals\n");
                printf("    lw $ra, 0($sp)        # restore return address\n");
                printf("    lw $fp, 4($sp)        # restore frame pointer\n");
                printf("    la $sp, 8($sp)        # restore stack pointer\n");
                printf("    jr $ra                # return to caller\n");
                break;
            }
            
            default:
                break;
        }
        
        curr = curr->next;
    }
    
    printf("\n__%s_exit:\n", func_name);
    printf("    la $sp, 0($fp)        # deallocate locals\n");
    printf("    lw $ra, 0($sp)        # restore return address\n");
    printf("    lw $fp, 4($sp)        # restore frame pointer\n");
    printf("    la $sp, 8($sp)        # restore stack pointer\n");
    printf("    jr $ra                # return to caller\n\n");
}