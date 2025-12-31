#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool validate_pathname(const char name[]); // Prototype for function to validate the filename
void convert_to_c(const char name[]); // Prototype for function to convert ml program to C
void insert_function(const char *line, FILE *C_file); // Prototype for function to translate ml functions to C functions
void add_expression(char *line, FILE *C_file, char *pointer, bool is_function, bool is_main); // Prototype for function to translate expressions to C
void process_print(char *line, FILE *C_file); // Prototype for function to handle print statements
void compile_program(const char execute_command[]); // Prototype for function to compile and execute new C program

int main(int argc, char *argv[])
{
    // Ensures the program has received the correct number of arguments
    if (argc < 2) {
        fprintf(stderr, "Usage: %s PATHNAME [ARGUMENTS]\n", argv[0]);
        exit(1);
    }

    // Initialises a string to hold the command to execute the ml function with its arguments
    char execute_command[BUFSIZ] = "./ml";
    if (argc > 2) {
        for (int i = 2; i < argc; i++) {
            if (!isdigit(atof(argv[i]))) {
                printf("%s", argv[i]);
                printf(" is digit\n");
            }
            strcat(execute_command, " ");
            strcat(execute_command, argv[i]);
        }
    }

    // Ensures the filename is a .ml file
    if (!validate_pathname(argv[1])) {
        fprintf(stderr, "! The file does not end in '.ml'.\n");
        exit(2);
    }

    // Converts the ml program to a C program
    convert_to_c(argv[1]);

    // Compiles and executes the translated C program
    compile_program(execute_command);

    return 0;
}

void convert_to_c(const char name[])
{
    // Open the given filename for reading
    FILE *ml_file = fopen(name, "r");
    if (ml_file == NULL) {
        fprintf(stderr, "! The pathname '%s' could not be opened.\n", name);
        exit(3);
    }
    // Open a new file for writing to hold the translated program
    FILE *C_file = fopen("ml-translated.c", "w");
    if (C_file == NULL) {
        fprintf(stderr, "! A file could not be created.\n");
        fclose(ml_file);
        exit(4);
    }

    // Ensures the stdio library is available in the new program
    fputs("#include <stdio.h>\n#include <stdlib.h>\n\n", C_file);

    // Writes all the data from the given file to the new file
    char buffer[BUFSIZ];
    bool has_contents = false;
    bool has_main = false;
    while (fgets(buffer, sizeof(buffer), ml_file) != NULL) {
        has_contents = true;

        // Skip the line if the first character is a comment, newline, or terminating character
        if (buffer[0] == '#' || buffer[0] == '\n' || buffer[0] == '\0') {
            continue;
        }

        // Terminate the program if the line is not left aligned
        if (buffer[0] == '\t') {
            fprintf(stderr, "! All lines in the program must be left aligned.\n");
            exit(12);
        }

        // Terminate the program if the line does not begin with a lowercase letter
        if (!islower(buffer[0])) {
            fprintf(stderr, "! The line begins with an invalid character.\n");
            exit(13);
        }

        char *return = strstr(buffer, "return")
        if 

        // Identify if the line is a function and process accordingly
        char *function = strstr(buffer, "function");
        if (function != NULL) {
            if (buffer != function) {
                fprintf(stderr, "! The 'function' keyword can only appear at the beginning of a line.\n");
                exit(50);
            }
            // Terminate execution if the main function has already been declared
            if (has_main) {
                fprintf(stderr, "! Functions must be declared before they are called.\n");
                exit(30);
            }

            insert_function(buffer, C_file);
            while (fgets(buffer, sizeof(buffer), ml_file)[0] == '\t') {
                // Identify if the current line has an assignment and replace them
                char *equals = strstr(buffer, "<-");
                if (equals != NULL) {
                    add_expression(buffer, C_file, equals, true, false);
                    continue;
                }

                // Identify if the current line is a print statement or function call
                char *print = strstr(buffer, "print");
                if (print != NULL) {
                    process_print(buffer, C_file);
                    continue;
                }

                // Add the line to the C file without changes if it does not require tweaking
                buffer[strlen(buffer) - 1] = '\0';
                fputs(buffer, C_file);
                fputs(";\n", C_file);
            }
            // Terminate the end of the function in the C file
            fputs("}\n\n", C_file);
        }

        // Identify if the line has any assignment characters and replace them
        char *equals = strstr(buffer, "<-");
        if (equals != NULL) {
            add_expression(buffer, C_file, equals, false, has_main);
            continue;
        }

        // If there are no more functions, initialise main (as functions have to be initialised first)
        if (!has_main) {
            has_main = true;
            fputs("\nint main(void) \n{\n", C_file);
        }

        // If there is a print statement, copy it to the C file
        char *print = strstr(buffer, "print");
        if (print != NULL) {
            process_print(buffer, C_file);
            continue;
        }

        // Copy the line over directly to main if nothing else applies
        fputs("\t", C_file);
        fputs(buffer, C_file);
    }

    // Finishes the main function if it exists
    if (has_main) {
        fputs("}", C_file);
    }

    // Creates the main function if it does not exist
    if (!has_main) {
        fputs("\nint main(void) \n{\n\t;\n}", C_file);
    }

    // Close both of the files to prevent read/write errors while executing the rest of the program
    fclose(ml_file);
    fclose(C_file);

    // Check to make sure the given file is not empty, and halt execution to prevent errors
    if (!has_contents) {
        fprintf(stderr, "! The .ml file was empty.\n");
        exit(5);
    }
}

void compile_program(const char execute_command[])
{
    // Compiles the program created
    int compile_status = system("cc ml-translated.c -o ml");
    if (compile_status != 0) {
        fprintf(stderr, "! The program could not be compiled.\n");
        exit(6);
    }

    // Executes the program created
    int execute_status = system(execute_command);
    if (execute_status != 0 && execute_status != 256) {
        fprintf(stderr, "! The program could not be executed.\n");
        exit(7);
    }
    
    // TURNED OFF FOR DEBUG ONLY
    /*
    // Removes the program file
    int remove_source = system("rm ml-translated.c");
    if (remove_source != 0) {
        fprintf(stderr, "! The program could not be removed.\n");
        exit(8);
    } */

    // Removes the executable file
    int remove_executable = system("rm ml");
    if (remove_executable != 0) {
        fprintf(stderr, "! The executable could not be removed.\n");
        exit(9);
    }
}

bool validate_pathname(const char name[])
{
    int length = strlen(name);
    // Check that the filename extension is '.ml'
    if (name[length - 3] == '.' && name[length - 2] == 'm' && name[length - 1]) {
        return true;
    }
    return false;
}

void insert_function(const char *line, FILE *C_file)
{
    // Initialise an array to hold the line 
    char function_call[100];

    // Initialise an array to hold the identifier name and loop over all characters in the line
    char identifier[13];
    int variable_count = 0;
    for (int i = strlen("function"); i < strlen(line); i++) {
        // Skip over whitespace in the line
        if (line[i] == ' ' || line[i] == '(' || line[i] == ')' || line[i] == ',') {
            continue;
        }
        if (line[i] == '#') {
            break;
        }

        // Copies the identifer name to the function call and adds a variable to the counter
        int position = 0;
        bool invalid = false;
        while (line[i] != ' ' && line[i] != '\n' && line[i] != '\0' && line[i] != ',' && line[i] != '(' && line[i] != ')') {
            // Ensures that comments are not copied over
            if (line[i] == '#') {
                break;
            }

            if (!islower(line[i])) {
                invalid = true;
            }

            identifier[position++] = line[i++];

            // Ensures the identifier name is valid
            if (position > 12) {
                invalid = true;
            }
        }
        identifier[position] = '\0';
        variable_count++;

        if (invalid) {
            fprintf(stderr, "! The identifier %s is not valid. Identifiers should be a maximum of 12 characters and only consist of lowercase letters.\n", identifier);
            exit(60);
        }

        // Copies the identifer name to the C file (depending on the amount of variables)
        if (variable_count == 1) {
            sprintf(function_call, "double %s(", identifier);
        } else if (variable_count == 2) {
            sprintf(function_call, "double %s", identifier);
        } else if (variable_count > 2) {
            sprintf(function_call, ", double %s", identifier);
        }
        fputs(function_call, C_file);
    }
    
    // Initialises the parameters of the function to void if there are no parameters
    if (variable_count == 1) {
        fputs("void", C_file);
    }

    // Adds ending syntax for C programs to the file
    fputs(") \n{\n", C_file);
}

void add_expression(char *line, FILE *C_file, char *pointer, bool is_function, bool is_main)
{
    // Replace the assignment operators
    *pointer = '=';
    *(pointer + 1) = ' ';

    // Calculate the end position of the line
    int index = 0;
    for (int i = 0; i < strlen(line); i++) {
        // Look for comments on the assignment line and remove them
        if (line[i] == '#') {
            index = i;
            while (line[i - 1] == ' ') {
                index -= 1;
                i--;
            }
            break;
        }

        // Look for the newline character and index it
        if (line[i] == '\n') {
            index = i;
            break;
        }

        index++;
    }

    // Terminate the line at the designated end of the line
    line[index] = '\0';

    // If the identifier is in a function (including the main function), correct the syntax
    if (is_function || is_main) {
        fputs("\t", C_file);
    }
    // Append the line to the C file with the converted variable
    fputs("double ", C_file);
    fputs(line, C_file);
    fputs(";\n", C_file);
}

void process_print(char *line, FILE *C_file)
{
    // Initialise flag to see if a function is being called or something is being printed
    bool print = true;

    // Loop over all characters on the line to see what type of function is being called
    int print_index = 0;
    for (int i = 0; i < strlen(line); i++) {
        if (line[i] == 't') {
            if (line[i + 1] != ' ') {
                print = false;
            }
            print_index = i + 2;
            break;
        }
    }

    // Execute if something is being printed
    if (print) {
        // Initialise a basic print statement and insert into the C file
        fputs("\tprintf(\"%6f\\n\"", C_file);

        // Loop through all characters in the line to extract identifiers and translate them into C
        int variable_count = 0;
        char identifier[100];
        for (int i = print_index; i < strlen(line); i++) {
            int position = 0;
            // Check for comments and stop processing at this point
            if (line[i] == '#') {
                break;
            }

            // Copies the identifier to an array
            while (line[i] != '\n' && line[i] != '\0') {
                // Check for comment characters
                if (line[i] == '#') {
                    i--;
                    break;
                }

                // Check for whitespace
                if (line[i] == ' ') {
                    i++;
                    continue;
                }
                identifier[position++] = line[i++];
            }
            identifier[position] = '\0';
            variable_count++;
            
            // Adds a comma for correct C syntax if there are identifiers
            if (variable_count > 1) {
                fprintf(stderr, "! Print statements only allow for one expression, but the program has multiple.\n");
                exit(40);
            }
            fputs(", ", C_file);

            // Put the identifer into the print statement
            fputs(identifier, C_file);
        }
        // Finish the print statement and move on
        fputs(");\n", C_file);

        // Ensures the print statement is not empty
        if (variable_count == 0) {
            fprintf(stderr, "! The print function requires and only accepts a single argument.\n");
            exit(20);
        }
    }

    // If the line is a function call, copy the line to the C file directly
    else {
        fputs("\t", C_file);
        fputs(line, C_file);
        fputs(";\n", C_file);
    }
}