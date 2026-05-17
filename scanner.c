/*
 * File: scanner.c
 * Author: Kayvon Pajouyan
 * Purpose: Takes input from stdin and converts in into tokens.
*/

#include "scanner.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

char* lexeme = NULL;
int line_number = 1;

Token keywd_or_id(char *str) {
    if (strcmp(str, "return") == 0) return kwRETURN; // return
    else if (strcmp(str, "int") == 0) return kwINT; // int
    else if (strcmp(str, "if") == 0) return kwIF; // if
    else if (strcmp(str, "else") == 0) return kwELSE; // else
    else if (strcmp(str, "while") == 0) return kwWHILE; // while
    else return ID; // letter { letter | digit | _ }	
}

static int next_char(void) {
    int ch = getchar();
    if (ch == '\n') {
        line_number++;
    }
    return ch;
}

Token get_token() {
    char buf[1024];
    char* ptr;

    char ch = next_char();
    while (isspace(ch)) {
        ch = next_char();
    }

    // frees lexeme
    if (lexeme != NULL) {
        free(lexeme);
        lexeme = NULL;
    }

    // checks for end of file
    if (ch == EOF) return EOF;

    // simple case checks, never need to look ahead
    if (ch == '(') { lexeme = strdup("("); return LPAREN; }     // (
    if (ch == ')') { lexeme = strdup(")"); return RPAREN; }     // )
    if (ch == '{') { lexeme = strdup("{"); return LBRACE; }     // {
    if (ch == '}') { lexeme = strdup("}"); return RBRACE; }     // }
    if (ch == ',') { lexeme = strdup(","); return COMMA; }      // ,
    if (ch == ';') { lexeme = strdup(";"); return SEMI; }       // ;
    if (ch == '+') { lexeme = strdup("+"); return opADD; }      // +
    if (ch == '-') { lexeme = strdup("-"); return opSUB; }      // -
    if (ch == '*') { lexeme = strdup("*"); return opMUL; }      // *

    // the following comparisons always require checking the next char in stdin
    if (ch == '/') { // skips comments and checks for /
        int next = getchar();
        if (next == '*') {
            int prev = 0;
            while (1) {
                int c = getchar();
                if (c == EOF) return EOF;
                if (prev == '*' && c == '/') break;
                prev = c;
            }
            return get_token();
        } else {
            if (next != EOF) ungetc(next, stdin);
            lexeme = strdup("/");
            return opDIV;
        }
    } else if (ch == '=') { // = ==
        int next = getchar();
        if (next == '=') {
            lexeme = strdup("==");
            return opEQ;
        } else {
            if (next != EOF) ungetc(next, stdin);
            lexeme = strdup("=");
            return opASSG;
        }
    } else if (ch == '!') { // =! !
        int next = getchar();
        if (next == '=') {
            lexeme = strdup("!=");
            return opNE;
        } else {
            if (next != EOF) ungetc(next, stdin);
            lexeme = strdup("!");
            return opNOT;
        }
    } else if (ch == '&') { // && UNDEF
        int next = getchar();
        if (next == '&') {
            lexeme = strdup("&&");
            return opAND;
        } else {
            if (next != EOF) ungetc(next, stdin);
            lexeme = strdup("&");
            return UNDEF;
        }
    } else if (ch == '|') { // || UNDEF
        int next = getchar();
        if (next == '|') {
            lexeme = strdup("||");
            return opOR;
        } else {
            if (next != EOF) ungetc(next, stdin);
            lexeme = strdup("|");
            return UNDEF;
        }
    } else if (ch == '<') { // < <=
        int next = getchar();
        if (next == '=') {
            lexeme = strdup("<=");
            return opLE;
        } else {
            if (next != EOF) ungetc(next, stdin);
            lexeme = strdup("<");
            return opLT;
        }
    } else if (ch == '>') { // > >=
        int next = getchar();
        if (next == '=') {
            lexeme = strdup(">=");
            return opGE;
        } else {
            if (next != EOF) ungetc(next, stdin);
            lexeme = strdup(">");
            return opGT;
        }
    } else if (isdigit(ch)) { // digit { digit } UNDEF 
        ptr = buf;
        *ptr++ = ch;
        int next = getchar();
        while (isdigit(next)) {
            *ptr++ = next;
            next = getchar();
        }
        *ptr = '\0';
        if (next != EOF) ungetc(next, stdin);
        lexeme = strdup(buf);
        return INTCON;
    } else if (isalpha(ch)) { // checks for ids and keywords
        ptr = buf;
        *ptr++ = ch;
        int next = getchar();
        while (isalnum(next) || next == '_') {
            *ptr++ = next;
            next = getchar();
        }
        *ptr = '\0';
        if (next != EOF) ungetc(next, stdin);
        lexeme = strdup(buf);
        return keywd_or_id(buf);
    }

    // sets the lexeme for unrecognized/undefined characters
    char tmp[2] = {ch, '\0'};
    lexeme = strdup(tmp);
    return UNDEF;
}