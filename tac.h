/*
 * File: tac.h
 * Author: Kayvon Pajouyan
 * Purpose: Three aderws instructions definitions
 */

#ifndef __TAC_H__
#define __TAC_H__

typedef enum {
    OP_INTCONST,      /* integer constant */
    OP_NAME           /* variable name (string) */
} OperandType;

typedef struct {
    OperandType operand_type;
    union {
        int iconst;       /* integer constant */
        char *name;       /* variable name */
    } val;
} Operand;

typedef enum {
    TAC_COPY,         /* x := y */
    TAC_ADD,          /* x := y + z */
    TAC_SUB,          /* x := y - z */
    TAC_MUL,          /* x := y * z */
    TAC_DIV,          /* x := y / z */
    TAC_UMINUS,       /* x := -y */
    
    TAC_IF_LE,        /* if x <= y goto L */
    TAC_IF_LT,        /* if x < y goto L */
    TAC_IF_GE,        /* if x >= y goto L */
    TAC_IF_GT,        /* if x > y goto L */
    TAC_IF_EQ,        /* if x == y goto L */
    TAC_IF_NE,        /* if x != y goto L */
    TAC_GOTO,         /* goto L */
    TAC_LABEL,        /* label L */
    
    TAC_ENTER,        /* enter f */
    TAC_LEAVE,        /* leave f */
    TAC_PARAM,        /* param x */
    TAC_CALL,         /* call f, n */
    TAC_RETURN,       /* return */
    TAC_GET_RETVAL,   /* get_retval x */
    TAC_SET_RETVAL    /* set_retval val */
} TACOpcode;

typedef struct Quad {
    TACOpcode op;          /* operation */
    Operand arg1;          /* first argument */
    Operand arg2;          /* second argument */
    Operand dest;          /* destination */
    int nargs;             /* for CALL: number of arguments */
    struct Quad *next;     /* next instruction */
} Quad;

Operand make_intconst_operand(int value);
Operand make_name_operand(char *name);
Operand make_null_operand(void);

Quad *make_quad(TACOpcode op, Operand dest, Operand arg1, Operand arg2);

Quad *append_quad(Quad *list1, Quad *list2);

char *new_temp_name(void);

void print_quad_list(Quad *head);

void free_quad_list(Quad *head);

#endif /* __TAC_H__ */