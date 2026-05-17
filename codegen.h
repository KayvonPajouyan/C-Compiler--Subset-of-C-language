/*
 * File: codegen.h
 * Author: Kayvon Pajouyan
 * Purpose: Code generation interface
 */

#ifndef __CODEGEN_H__
#define __CODEGEN_H__

/*
 * generate_code: where code generation begins
 * 
 * Takes the Ast bvuilt from the parser and converts it into MIPS assembly code
 */
void generate_code(void *func_ast);
void register_global_var(char *name);

#endif /* __CODEGEN_H__ */