/*
 * File: parser.c
 * Author: Kayvon Pajouyan
 * Purpose: Parser with AST construction for G2 subset of C--
 */
#include <stdio.h>
#include <string.h>
#include "scanner.h"
#include "ast.h"
#include <stdlib.h>
#include "codegen.h"

typedef enum { VAR, FUNC, PARAM } SymbolType;

typedef struct Symbol {
    char *name;
    SymbolType type;
    int param;
    struct Symbol *next;
} Symbol;

typedef struct SymbolTable {
    Symbol *head;
} SymbolTable;

/* External AST constructor functions */
extern void *ast_func_def(char *name, char **argnames, int nargs, void *body);
extern void *ast_func_call(char *callee, void *args);
extern void *ast_if_stmt(void *expr, void *then_stmt, void *else_stmt);
extern void *ast_while_stmt(void *expr, void *body);
extern void *ast_assg(char *lhs, void *rhs);
extern void *ast_return(void *expr);
extern void *ast_stmt_list(void *head, void *rest);
extern void *ast_expr_list(void *head, void *rest);
extern void *ast_identifier(char *name);
extern void *ast_intconst(int value);
extern void *ast_binop(NodeType ntype, void *operand1, void *operand2);

extern char *lexeme;
extern int chk_decl_flag;
extern int print_ast_flag;
extern int gen_code_flag;
extern int line_number;
int curr_tok;
int error = 0;

SymbolTable global_table = { NULL };
SymbolTable local_table  = { NULL };
int in_function = 0;

/* Function prototypes */
void prog();
void *decl_or_func();
void id_list();
void id_list_tail();
void type();
void *opt_formals(Symbol *func_sym, char ***argnames_out, int *nargs_out);
void *formals(Symbol *func_sym, char ***argnames_out, int *nargs_out);
void opt_var_decls();
void var_decl();
void *opt_stmt_list();
void *stmt();
void *while_stmt();
void *if_stmt();
void *assg_stmt();
void *return_stmt();
void *fn_call();
void *opt_expr_list();
void *expr_list();
void *bool_exp();
void *bool_term();
void *bool_factor();
void *arith_exp();
void *term();
void *factor();
NodeType relop();
void match(Token expected, char *str);
void init_symbol_table();

const char* getTokName(Token tok) {
   switch (tok) {
      case UNDEF: return "UNDEF";
      case ID: return "ID";
      case INTCON: return "INTCON";
      case LPAREN : return "LPAREN";
      case RPAREN : return "RPAREN";
      case LBRACE : return "LBRACE";
      case RBRACE : return "RBRACE";
      case COMMA : return "COMMA";
      case SEMI : return "SEMI";
      case kwINT : return "kwINT";
      case kwIF : return "kwIF";
      case kwELSE : return "kwELSE";
      case kwWHILE : return "kwWHILE";
      case kwRETURN : return "kwRETURN";
      case opASSG : return "opASSG";
      case opADD : return "opADD";
      case opSUB : return "opSUB";
      case opMUL: return "opMUL";
      case opDIV : return "opDIV";
      case opEQ : return "opEQ";
      case opNE : return "opNE";
      case opGT : return "opGT";
      case opGE : return "opGE";
      case opLT : return "opLT";
      case opLE : return "opLE";
      case opAND : return "opAND";
      case opOR : return "opOR";
      case opNOT : return "opNOT";
   }
   return "UNKNOWN";
}

typedef struct FuncList {
    void *func_ast;
    struct FuncList *next;
} FuncList;

static FuncList *func_list_head = NULL;
static FuncList *func_list_tail = NULL;

void store_function(void *func_ast) {
    FuncList *node = malloc(sizeof(FuncList));
    node->func_ast = func_ast;
    node->next = NULL;
    
    if (!func_list_head) {
        func_list_head = func_list_tail = node;
    } else {
        func_list_tail->next = node;
        func_list_tail = node;
    }
}

char *save_lexeme(void) {
    if (!lexeme) return NULL;
    char *s = strdup(lexeme);
    if (!s) { 
        fprintf(stderr, "ERROR: out of memory at LINE %d\n", line_number); 
        exit(1); 
    }
    return s;
}

int insert(SymbolTable *table, char *name, SymbolType t) {
    Symbol *curr = table->head;
    while (curr) {
        if (strcmp(curr->name, name) == 0) return 0;
        curr = curr->next;
    }
    Symbol *new_sym = malloc(sizeof(Symbol));
    new_sym->name = strdup(name);
    new_sym->type = t;
    new_sym->param = 0;
    new_sym->next = table->head;
    table->head = new_sym;
    return 1;
}

Symbol *find_symbol(char *name) {
    Symbol *curr;
    if (in_function) {
        curr = local_table.head;
        while (curr) {
            if (strcmp(curr->name, name) == 0) return curr;
            curr = curr->next;
        }
    }
    curr = global_table.head;
    while (curr) {
        if (strcmp(curr->name, name) == 0) return curr;
        curr = curr->next;
    }
    return NULL;
}

void clear_local() {
    Symbol *curr = local_table.head;
    while (curr) {
        Symbol *tmp = curr;
        curr = curr->next;
        free(tmp->name);
        free(tmp);
    }
    local_table.head = NULL;
}

void init_symbol_table() {
    Symbol *println_sym = malloc(sizeof(Symbol));
    println_sym->name = strdup("println");
    println_sym->type = FUNC;
    println_sym->param = 1;
    println_sym->next = global_table.head;
    global_table.head = println_sym;
}

void prog() {
    while (curr_tok == kwINT) {
        decl_or_func();
    }

    if (gen_code_flag) {
        extern void emit_assembly_headers(void);
        emit_assembly_headers();
        
        FuncList *curr = func_list_head;
        while (curr) {
            generate_code(curr->func_ast);
            curr = curr->next;
        }
    }
}

void *decl_or_func() {
    if (curr_tok == kwINT) {
        type();
        char *name = save_lexeme();
        match(ID, "decl_or_func");

        if (curr_tok == LPAREN) {
            Symbol *func_sym = NULL;
            if (chk_decl_flag) {
                Symbol *existing = find_symbol(name);
                if (existing && strcmp(name, "println") != 0) {
                    fprintf(stderr, "ERROR: LINE %d: multiply declared name %s\n", line_number, name);
                    error = 1;
                } else if (!existing) {
                    insert(&global_table, name, FUNC);
                }
                func_sym = find_symbol(name);
                if (func_sym) func_sym->param = 0;
            }

            in_function = 1;
            clear_local(); 
            match(LPAREN, "decl_or_func");
            
            char **argnames = NULL;
            int nargs = 0;
            opt_formals(func_sym, &argnames, &nargs);
            
            match(RPAREN, "decl_or_func");
            match(LBRACE, "decl_or_func");
            opt_var_decls();
            void *body = opt_stmt_list();
            match(RBRACE, "decl_or_func");
            
            void *func_ast = ast_func_def(name, argnames, nargs, body);

            if (print_ast_flag) {
                print_ast(func_ast);
            }

            if (gen_code_flag) {
                store_function(func_ast);
            }
            clear_local();
            in_function = 0;
            free(name);
            return func_ast;
        } else {
            if (chk_decl_flag && !insert(&global_table, name, VAR)) {
                fprintf(stderr, "ERROR: LINE %d: multiply declared name %s\n", line_number, name);
                error = 1;
            }
            if (gen_code_flag) {
                register_global_var(name);
            }
            id_list_tail();
            match(SEMI, "decl_or_func");
            free(name);
        }
    }
    return NULL;
}

void var_decl() {
    if (curr_tok == kwINT) {
        type();
        id_list();
        match(SEMI, "var_decl");
    }
}

void id_list() {
    char *name = save_lexeme();
    match(ID, "id_list");
    if (chk_decl_flag) {
        if (in_function) {
            if (!insert(&local_table, name, VAR)) {
                fprintf(stderr, "ERROR: LINE %d: multiply declared name %s\n", line_number, name);
                error = 1;
            }
        } else {
            if (!insert(&global_table, name, VAR)) {
                fprintf(stderr, "ERROR: LINE %d: multiply declared name %s\n", line_number, name);
                error = 1;
            }
        }
    }
    free(name);
    id_list_tail();
}

void id_list_tail() {
    if (curr_tok == COMMA) {
        match(COMMA, "");
        char *name = save_lexeme();
        match(ID, "");
        if (chk_decl_flag) {
            if (in_function) {
                if (!insert(&local_table, name, VAR)) {
                    fprintf(stderr, "ERROR: LINE %d: multiply declared name %s\n", line_number, name);
                    error = 1;
                }
            } else {
                if (!insert(&global_table, name, VAR)) {
                    fprintf(stderr, "ERROR: LINE %d: multiply declared name %s\n", line_number, name);
                    error = 1;
                }
            }
        }
        free(name);
        id_list_tail();
    }
}

void type() {
    if (curr_tok == kwINT) {
        match(kwINT, "type");
    }
}

void *opt_formals(Symbol *func_sym, char ***argnames_out, int *nargs_out) {
    if (curr_tok == kwINT) {
        return formals(func_sym, argnames_out, nargs_out);
    }
    *argnames_out = NULL;
    *nargs_out = 0;
    return NULL;
}

void *formals(Symbol *func_sym, char ***argnames_out, int *nargs_out) {
    int capacity = 4;
    char **names = malloc(capacity * sizeof(char *));
    int count = 0;
    
    while (curr_tok == kwINT) {
        type();
        char *name = save_lexeme();
        match(ID, "");
        
        if (count >= capacity) {
            capacity *= 2;
            names = realloc(names, capacity * sizeof(char *));
        }
        names[count++] = strdup(name);
        
        if (chk_decl_flag) {
            if (!insert(&local_table, name, PARAM)) {
                fprintf(stderr, "ERROR: LINE %d: multiply declared name %s\n", line_number, name);
                error = 1;
            } else if (func_sym) {
                func_sym->param++;
            }
        }
        free(name);

        while (curr_tok == COMMA) {
            match(COMMA, "");
            type();
            name = save_lexeme();
            match(ID, "");
            
            if (count >= capacity) {
                capacity *= 2;
                names = realloc(names, capacity * sizeof(char *));
            }
            names[count++] = strdup(name);
            
            if (chk_decl_flag) {
                if (!insert(&local_table, name, PARAM)) {
                    fprintf(stderr, "ERROR: LINE %d: multiply declared name %s\n", line_number, name);
                    error = 1;
                } else if (func_sym) {
                    func_sym->param++;
                }
            }
            free(name);
        }
        break;
    }
    
    *argnames_out = names;
    *nargs_out = count;
    return NULL;
}

void opt_var_decls() {
    if (curr_tok == kwINT) {
        var_decl();
        opt_var_decls();
    }
}

void *opt_stmt_list() {
    if (curr_tok == ID || curr_tok == kwIF || curr_tok == kwRETURN || 
        curr_tok == LBRACE || curr_tok == SEMI || curr_tok == kwWHILE) {
        void *s = stmt();
        void *rest = opt_stmt_list();
        
        return ast_stmt_list(s, rest);
    }
    return NULL;
}

void *stmt() {
    if (curr_tok == ID) {
        char *name = save_lexeme();
        match(ID, "");

        Symbol *sym = NULL;
        if (chk_decl_flag) {
            sym = find_symbol(name);
        }

        if (curr_tok == LPAREN) {
            if (chk_decl_flag) {
                if (!sym) {
                    fprintf(stderr, "ERROR: LINE %d : undeclared identifier: %s\n",
                            line_number, name);
                    error = 1;
                } else if (sym->type != FUNC) {
                    fprintf(stderr, "ERROR: LINE %d [fn_call] Callee is not a function: %s\n",
                            line_number, name);
                    error = 1;
                }
            }

            match(LPAREN, "");
            void *args = opt_expr_list();
            match(RPAREN, "");

            if (chk_decl_flag && sym && sym->type == FUNC) {
                int arg_count = 0;
                void *tmp = args;
                while (tmp != NULL) {
                    arg_count++;
                    tmp = expr_list_rest(tmp);
                }
                if (arg_count != sym->param) {
                    fprintf(stderr, "ERROR: LINE %d [fn_call] wrong number of arguments for %s (expected %d, got %d)\n",
                            line_number, name, sym->param, arg_count);
                    error = 1;
                }
            }

            match(SEMI, "");
            void *call = ast_func_call(name, args);
            free(name);
            return call;
        }
        else if (curr_tok == opASSG) {
            if (chk_decl_flag) {
                if (!sym) {
                    fprintf(stderr, "ERROR: LINE %d [assg_stmt] Undeclared identifier: %s\n",
                            line_number, name);
                    error = 1;
                } else if (sym->type != VAR && sym->type != PARAM) {
                    fprintf(stderr, "ERROR: LINE %d [assg_stmt] Left-hand side is not a variable: %s\n",
                            line_number, name);
                    error = 1;
                }
            }

            match(opASSG, "");
            void *rhs = arith_exp();
            match(SEMI, "assg_or_fn_call");
            void *assg = ast_assg(name, rhs);
            free(name);
            return assg;
        }
        else {
            fprintf(stderr, "ERROR: syntax error at LINE %d\n", line_number);
            error = 1;
            free(name);
        }
        return NULL;
    }
    else if (curr_tok == kwWHILE) { return while_stmt(); }
    else if (curr_tok == kwIF) { return if_stmt(); }
    else if (curr_tok == kwRETURN) { return return_stmt(); }
    else if (curr_tok == LBRACE) { 
        match(LBRACE, ""); 
        void *stmts = opt_stmt_list(); 
        match(RBRACE, "stmt");
        return stmts;
    }
    else if (curr_tok == SEMI) { 
        match(SEMI, ""); 
        return NULL;
    }

    fprintf(stderr, "ERROR: syntax error at LINE %d\n", line_number);
    error = 1;
    return NULL;
}

void *if_stmt() {
    if (curr_tok == kwIF) {
        match(kwIF, "if_stmt");
        match(LPAREN, "if_stmt");
        void *expr = bool_exp();
        match(RPAREN, "if_stmt");
        void *then_part = stmt();
        void *else_part = NULL;
        if (curr_tok == kwELSE) {
            match(kwELSE, "if_stmt");
            else_part = stmt();
        }
        return ast_if_stmt(expr, then_part, else_part);
    }
    return NULL;
}

void *while_stmt() {
    if (curr_tok == kwWHILE) {
        match(kwWHILE, "while_stmt");
        match(LPAREN, "while_stmt");
        void *expr = bool_exp();
        match(RPAREN, "while_stmt");
        void *body = stmt();
        return ast_while_stmt(expr, body);
    }
    return NULL;
}

void *return_stmt() {
    if (curr_tok == kwRETURN) {
        match(kwRETURN, "");
        void *expr = NULL;
        if (curr_tok == ID || curr_tok == INTCON || curr_tok == LPAREN || curr_tok == opSUB) {
            expr = arith_exp();
        }
        match(SEMI, "return_stmt");
        return ast_return(expr);
    }
    return NULL;
}

void *opt_expr_list() {
    if (curr_tok == ID || curr_tok == INTCON || curr_tok == LPAREN || curr_tok == opSUB) {
        return expr_list();
    }
    return NULL;
}

void *expr_list() {
    if (curr_tok == ID || curr_tok == INTCON || curr_tok == LPAREN || curr_tok == opSUB) {
        void *head = arith_exp();
        void *rest = NULL;
        if (curr_tok == COMMA) {
            match(COMMA, "expr_list");
            rest = expr_list();
        }
        return ast_expr_list(head, rest);
    }
    return NULL;
}

void *bool_factor() {
    void *left = arith_exp();
    
    if (curr_tok == opEQ || curr_tok == opNE || curr_tok == opLE || 
        curr_tok == opLT || curr_tok == opGE || curr_tok == opGT) {
        NodeType op = relop();
        void *right = arith_exp();
        return ast_binop(op, left, right);
    }
    
    return left;
}

void *bool_term() {
    void *left = bool_factor();
    
    while (curr_tok == opAND) {
        match(opAND, "bool_term");
        void *right = bool_factor();
        left = ast_binop(AND, left, right);
    }
    
    return left;
}

void *bool_exp() {
    void *left = bool_term();
    
    while (curr_tok == opOR) {
        match(opOR, "bool_exp");
        void *right = bool_term();
        left = ast_binop(OR, left, right);
    }
    
    return left;
}

void *factor() {
    if (curr_tok == ID) {
        char *name = save_lexeme();
        match(ID, "factor");
        
        if (curr_tok == LPAREN) {
            Symbol *sym = NULL;
            if (chk_decl_flag) {
                sym = find_symbol(name);
                if (!sym) {
                    fprintf(stderr, "ERROR: LINE %d : undeclared identifier: %s\n",
                            line_number, name);
                    error = 1;
                } else if (sym->type != FUNC) {
                    fprintf(stderr, "ERROR: LINE %d [factor] Callee is not a function: %s\n",
                            line_number, name);
                    error = 1;
                }
            }
            
            match(LPAREN, "factor");
            void *args = opt_expr_list();
            match(RPAREN, "factor");
            
            if (chk_decl_flag && sym && sym->type == FUNC) {
                int arg_count = 0;
                void *tmp = args;
                while (tmp != NULL) {
                    arg_count++;
                    tmp = expr_list_rest(tmp);
                }
                if (arg_count != sym->param) {
                    fprintf(stderr, "ERROR: LINE %d [factor] wrong number of arguments for %s (expected %d, got %d)\n",
                            line_number, name, sym->param, arg_count);
                    error = 1;
                }
            }
            
            void *call = ast_func_call(name, args);
            free(name);
            return call;
        } else {
            if (chk_decl_flag) {
                Symbol *sym = find_symbol(name);
                if (!sym) {
                    fprintf(stderr, "ERROR: LINE %d : undeclared identifier: %s\n", 
                            line_number, name);
                    error = 1;
                } else if (sym->type == FUNC) {
                    fprintf(stderr, "ERROR: LINE %d [factor] Arithmetic operation on a function: %s\n",
                            line_number, name);
                    error = 1;
                }
            }
            
            void *id = ast_identifier(name);
            free(name);
            return id;
        }
    } 
    else if (curr_tok == INTCON) {
        int val = atoi(lexeme);
        match(INTCON, "factor");
        return ast_intconst(val);
    }
    else if (curr_tok == LPAREN) {
        match(LPAREN, "factor");
        void *expr = arith_exp();
        match(RPAREN, "factor");
        return expr;
    }
    else if (curr_tok == opSUB) {
        match(opSUB, "factor");
        void *operand = factor();
        return ast_binop(UMINUS, operand, NULL);
    }
    else {
        if (lexeme) {
            fprintf(stderr, "ERROR: LINE %d [factor]: unexpected token %s [lexeme = %s]\n", 
                    line_number, getTokName(curr_tok), lexeme);
        } else {
            fprintf(stderr, "ERROR: LINE %d [factor]: unexpected token %s [lexeme = ]\n", 
                    line_number, getTokName(curr_tok));
        }
        error = 1;
        return NULL;
    }
}

void *term() {
    void *left = factor();
    
    while (curr_tok == opMUL || curr_tok == opDIV) {
        NodeType op = (curr_tok == opMUL) ? MUL : DIV;
        match(curr_tok, "term");
        void *right = factor();
        left = ast_binop(op, left, right);
    }
    
    return left;
}

void *arith_exp() {
    void *left = term();
    
    while (curr_tok == opADD || curr_tok == opSUB) {
        NodeType op = (curr_tok == opADD) ? ADD : SUB;
        match(curr_tok, "arith_exp");
        void *right = term();
        left = ast_binop(op, left, right);
    }
    
    return left;
}

NodeType relop() {
    NodeType op = EQ;
    if (curr_tok == opEQ) {
        op = EQ;
        match(opEQ, "relop");
    } else if (curr_tok == opNE) {
        op = NE;
        match(opNE, "relop");
    } else if (curr_tok == opLE) {
        op = LE;
        match(opLE, "relop");
    } else if (curr_tok == opLT) {
        op = LT;
        match(opLT, "relop");
    } else if (curr_tok == opGE) {
        op = GE;
        match(opGE, "relop");
    } else if (curr_tok == opGT) {
        op = GT;
        match(opGT, "relop");
    } else {
        if (lexeme) {
            fprintf(stderr, "ERROR: LINE %d [relop]: unexpected token %s [lexeme = %s]\n", 
                    line_number, getTokName(curr_tok), lexeme);
        } else {
            fprintf(stderr, "ERROR: LINE %d [relop]: unexpected token %s [lexeme = ]\n", 
                    line_number, getTokName(curr_tok));
        }
        error = 1;
    }
    return op;
}

void match(Token expected, char* str) {
    if (curr_tok == expected) {
        curr_tok = get_token();
    } else {
        if (strlen(str) > 0) {
            if (lexeme) {
                fprintf(stderr, "ERROR: LINE %d [%s]: unexpected token %s [lexeme = %s]\n", 
                        line_number, str, getTokName(curr_tok), lexeme);
            } else {
                fprintf(stderr, "ERROR: LINE %d [%s]: unexpected token %s [lexeme = ]\n", 
                        line_number, str, getTokName(curr_tok));
            }
        }
        error = 1;
        if (expected != SEMI && expected != RBRACE && expected != RPAREN) {
            fprintf(stderr, "ERROR: syntax error at LINE %d\n", line_number);
        }
        return;
    }
}

int parse() {
    if (chk_decl_flag || gen_code_flag) {
        init_symbol_table();
    }

    curr_tok = get_token();
    prog();
    
    if (curr_tok != EOF) {
        if (lexeme) {
            fprintf(stderr, "ERROR: LINE %d [decl_or_func]: unexpected token %s [lexeme = %s]\n",
                    line_number, getTokName(curr_tok), lexeme);
        } else {
            fprintf(stderr, "ERROR: LINE %d [decl_or_func]: unexpected token %s [lexeme = ]\n",
                    line_number, getTokName(curr_tok));
        }
        error = 1;
    }
    
    return error;
}