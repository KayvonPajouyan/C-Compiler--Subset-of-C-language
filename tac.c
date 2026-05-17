
/*
 * File: tac.c
 * Author: Kayvon Pajouyan
 * Purpose: AST to three address code converter
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tac.h"

static int temp_counter = 0;

char *new_temp_name(void) {
    char *temp = malloc(16);
    sprintf(temp, "_t%d", temp_counter++);
    return temp;
}

Operand make_null_operand(void) {
    Operand op;
    op.operand_type = OP_INTCONST;
    op.val.iconst = 0;
    return op;
}

Operand make_intconst_operand(int value) {
    Operand op;
    op.operand_type = OP_INTCONST;
    op.val.iconst = value;
    return op;
}

Operand make_name_operand(char *name) {
    Operand op;
    if (name) {
        op.operand_type = OP_NAME;
        op.val.name = strdup(name);
    } else {
        op.operand_type = OP_INTCONST;
        op.val.iconst = 0;
    }
    return op;
}

Quad *make_quad(TACOpcode op, Operand dest, Operand arg1, Operand arg2) {
    Quad *q = malloc(sizeof(Quad));
    q->op = op;
    q->dest = dest;
    q->arg1 = arg1;
    q->arg2 = arg2;
    q->nargs = 0;
    q->next = NULL;
    return q;
}

Quad *append_quad(Quad *list1, Quad *list2) {
    if (!list1) return list2;
    if (!list2) return list1;
    
    Quad *curr = list1;
    while (curr->next) {
        curr = curr->next;
    }
    curr->next = list2;
    return list1;
}

static void print_operand(Operand op) {
    switch (op.operand_type) {
        case OP_INTCONST:
            printf("%d", op.val.iconst);
            break;
        case OP_NAME:
            if (op.val.name) {
                printf("%s", op.val.name);
            } else {
                printf("NULL");
            }
            break;
    }
}

void print_quad_list(Quad *head) {
    Quad *curr = head;
    while (curr) {
        switch (curr->op) {
            case TAC_COPY:
                print_operand(curr->dest);
                printf(" := ");
                print_operand(curr->arg1);
                printf("\n");
                break;
                
            case TAC_ADD:
                print_operand(curr->dest);
                printf(" := ");
                print_operand(curr->arg1);
                printf(" + ");
                print_operand(curr->arg2);
                printf("\n");
                break;
                
            case TAC_SUB:
                print_operand(curr->dest);
                printf(" := ");
                print_operand(curr->arg1);
                printf(" - ");
                print_operand(curr->arg2);
                printf("\n");
                break;
                
            case TAC_MUL:
                print_operand(curr->dest);
                printf(" := ");
                print_operand(curr->arg1);
                printf(" * ");
                print_operand(curr->arg2);
                printf("\n");
                break;
                
            case TAC_DIV:
                print_operand(curr->dest);
                printf(" := ");
                print_operand(curr->arg1);
                printf(" / ");
                print_operand(curr->arg2);
                printf("\n");
                break;
                
            case TAC_UMINUS:
                print_operand(curr->dest);
                printf(" := -");
                print_operand(curr->arg1);
                printf("\n");
                break;
                
            case TAC_PARAM:
                printf("param ");
                print_operand(curr->arg1);
                printf("\n");
                break;
                
            case TAC_CALL:
                printf("call ");
                print_operand(curr->arg1);
                printf(", %d", curr->nargs);
                printf("\n");
                break;
                
            case TAC_RETURN:
                printf("return\n");
                break;
                
            case TAC_GET_RETVAL:
                printf("get_retval ");
                print_operand(curr->dest);
                printf("\n");
                break;
                
            case TAC_SET_RETVAL:
                printf("set_retval ");
                print_operand(curr->arg1);
                printf("\n");
                break;
                
            case TAC_ENTER:
                printf("enter ");
                print_operand(curr->dest);
                printf("\n");
                break;
                
            case TAC_LEAVE:
                printf("leave ");
                print_operand(curr->dest);
                printf("\n");
                break;
                
            case TAC_LABEL:
                printf("label L%d\n", curr->dest.val.iconst);
                break;
                
            case TAC_GOTO:
                printf("goto L%d\n", curr->dest.val.iconst);
                break;
                
            case TAC_IF_LE:
                printf("if ");
                print_operand(curr->arg1);
                printf(" <= ");
                print_operand(curr->arg2);
                printf(" goto L%d\n", curr->dest.val.iconst);
                break;
                
            case TAC_IF_LT:
                printf("if ");
                print_operand(curr->arg1);
                printf(" < ");
                print_operand(curr->arg2);
                printf(" goto L%d\n", curr->dest.val.iconst);
                break;
                
            case TAC_IF_GE:
                printf("if ");
                print_operand(curr->arg1);
                printf(" >= ");
                print_operand(curr->arg2);
                printf(" goto L%d\n", curr->dest.val.iconst);
                break;
                
            case TAC_IF_GT:
                printf("if ");
                print_operand(curr->arg1);
                printf(" > ");
                print_operand(curr->arg2);
                printf(" goto L%d\n", curr->dest.val.iconst);
                break;
                
            case TAC_IF_EQ:
                printf("if ");
                print_operand(curr->arg1);
                printf(" == ");
                print_operand(curr->arg2);
                printf(" goto L%d\n", curr->dest.val.iconst);
                break;
                
            case TAC_IF_NE:
                printf("if ");
                print_operand(curr->arg1);
                printf(" != ");
                print_operand(curr->arg2);
                printf(" goto L%d\n", curr->dest.val.iconst);
                break;
                
            default:
                printf("/* unknown op %d */\n", curr->op);
                break;
        }
        curr = curr->next;
    }
}

void free_quad_list(Quad *head) {
    while (head) {
        Quad *tmp = head;
        head = head->next;
        
        if (tmp->dest.operand_type == OP_NAME && tmp->dest.val.name) {
            free(tmp->dest.val.name);
        }
        if (tmp->arg1.operand_type == OP_NAME && tmp->arg1.val.name) {
            free(tmp->arg1.val.name);
        }
        if (tmp->arg2.operand_type == OP_NAME && tmp->arg2.val.name) {
            free(tmp->arg2.val.name);
        }
        
        free(tmp);
    }
}