all: compile

compile: driver.o scanner.o parser.o ast.o ast-print.o codegen.o tac.o
	gcc -Wall -g driver.o scanner.o parser.o ast.o ast-print.o codegen.o tac.o -o compile

scanner: scanner-driver.c scanner.c scanner.h
	gcc -Wall -g scanner-driver.c scanner.c -o scanner


driver.o: driver.c
	gcc -Wall -g -c driver.c

scanner.o: scanner.c scanner.h
	gcc -Wall -g -c scanner.c

parser.o: parser.c scanner.h ast.h
	gcc -Wall -g -c parser.c

ast.o: ast.c ast.h
	gcc -Wall -g -c ast.c

ast-print.o: ast-print.c ast.h
	gcc -Wall -g -c ast-print.c

codegen.o: codegen.c codegen.h ast.h tac.h
	gcc -Wall -g -c codegen.c

tac.o: tac.c tac.h
	gcc -Wall -g -c tac.c

clean:
	rm -f compile scanner *.o