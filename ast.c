/*
 * File: ast.c
 * Author: Kayvon Pajouyan
 * Purpose: Implementation of AST node structures and getter functions
 */

#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "ast.h"

typedef struct ASTnode {
    NodeType ntype;
    union {
        
        // func def
        struct {
            char *name;
            char **argnames;
            int nargs;
            void *body;
        } func_def;
        
        //fn_call
        struct {
            char *callee;
            void *args;
        } func_call;
        
        //if
        struct {  /* IF */
            void *expr;
            void *then_stmt;
            void *else_stmt;
        } if_stmt;
        
        //while
        struct {  /* WHILE */
            void *expr;
            void *body;
        } while_stmt;
        
        // assingment
        struct {  /* ASSG */
            char *lhs;
            void *rhs;
        } assg;
        
        //return
        struct {  /* RETURN */
            void *expr;
        } return_stmt;
        
        //stmt_lst or expr_lst
        struct {
            void *head;
            void *rest;
        } list;
        
        //indentifier
        struct {
            char *name;
        } identifier;
        
        // intcon
        struct {
            int value;
        } intconst;
        
        // ops
        struct {
            void *operand1;
            void *operand2;
        } binop;
    } val;
} ASTnode;

void *ast_func_def(char *name, char **argnames, int nargs, void *body) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = FUNC_DEF;
    node->val.func_def.name = strdup(name);
    node->val.func_def.argnames = argnames;
    node->val.func_def.nargs = nargs;
    node->val.func_def.body = body;
    return node;
}

void *ast_func_call(char *callee, void *args) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = FUNC_CALL;
    node->val.func_call.callee = strdup(callee);
    node->val.func_call.args = args;
    return node;
}

void *ast_if_stmt(void *expr, void *then_stmt, void *else_stmt) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = IF;
    node->val.if_stmt.expr = expr;
    node->val.if_stmt.then_stmt = then_stmt;
    node->val.if_stmt.else_stmt = else_stmt;
    return node;
}

void *ast_while_stmt(void *expr, void *body) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = WHILE;
    node->val.while_stmt.expr = expr;
    node->val.while_stmt.body = body;
    return node;
}

void *ast_assg(char *lhs, void *rhs) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = ASSG;
    node->val.assg.lhs = strdup(lhs);
    node->val.assg.rhs = rhs;
    return node;
}

void *ast_return(void *expr) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = RETURN;
    node->val.return_stmt.expr = expr;
    return node;
}

void *ast_stmt_list(void *head, void *rest) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = STMT_LIST;
    node->val.list.head = head;
    node->val.list.rest = rest;
    return node;
}

void *ast_expr_list(void *head, void *rest) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = EXPR_LIST;
    node->val.list.head = head;
    node->val.list.rest = rest;
    return node;
}

void *ast_identifier(char *name) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = IDENTIFIER;
    node->val.identifier.name = strdup(name);
    return node;
}

void *ast_intconst(int value) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = INTCONST;
    node->val.intconst.value = value;
    return node;
}

void *ast_binop(NodeType ntype, void *operand1, void *operand2) {
    ASTnode *node = malloc(sizeof(ASTnode));
    node->ntype = ntype;
    node->val.binop.operand1 = operand1;
    node->val.binop.operand2 = operand2;
    return node;
}

NodeType ast_node_type(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL);
    return node->ntype;
}

char *func_def_name(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == FUNC_DEF);
    return node->val.func_def.name;
}

int func_def_nargs(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == FUNC_DEF);
    return node->val.func_def.nargs;
}

char *func_def_argname(void *ptr, int n) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == FUNC_DEF);
    assert(n > 0 && n <= node->val.func_def.nargs);
    return node->val.func_def.argnames[n - 1];
}

void *func_def_body(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == FUNC_DEF);
    return node->val.func_def.body;
}

char *func_call_callee(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == FUNC_CALL);
    return node->val.func_call.callee;
}

void *func_call_args(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == FUNC_CALL);
    return node->val.func_call.args;
}

void *stmt_list_head(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == STMT_LIST);
    return node->val.list.head;
}

void *stmt_list_rest(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == STMT_LIST);
    return node->val.list.rest;
}

void *expr_list_head(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == EXPR_LIST);
    return node->val.list.head;
}

void *expr_list_rest(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == EXPR_LIST);
    return node->val.list.rest;
}

char *expr_id_name(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == IDENTIFIER);
    return node->val.identifier.name;
}

int expr_intconst_val(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == INTCONST);
    return node->val.intconst.value;
}

void *expr_operand_1(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL);
    return node->val.binop.operand1;
}

void *expr_operand_2(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL);
    return node->val.binop.operand2;
}

void *stmt_if_expr(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == IF);
    return node->val.if_stmt.expr;
}

void *stmt_if_then(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == IF);
    return node->val.if_stmt.then_stmt;
}

void *stmt_if_else(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == IF);
    return node->val.if_stmt.else_stmt;
}

char *stmt_assg_lhs(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == ASSG);
    return node->val.assg.lhs;
}

void *stmt_assg_rhs(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == ASSG);
    return node->val.assg.rhs;
}

void *stmt_while_expr(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == WHILE);
    return node->val.while_stmt.expr;
}

void *stmt_while_body(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == WHILE);
    return node->val.while_stmt.body;
}

void *stmt_return_expr(void *ptr) {
    ASTnode *node = ptr;
    assert(node != NULL && node->ntype == RETURN);
    return node->val.return_stmt.expr;
}