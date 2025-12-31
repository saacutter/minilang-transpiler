#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ARGUMENT_LENGTH         argc - 2
#define EXECUTION_LENGTH        argc + 1
#define MAX_IDENTIFIER_LENGTH   12
#define KILOBYTE_BUFFER         1024
#define SMALL_BUFFER            100

void convert_to_c(const char *ml_filename, const char *new_filename, double arguments[], int argument_length); // Prototype for function to convert ml program to C
void process_line(const char *line, bool is_function, bool has_main, const char *translated_filename); // Prototype for function to error check each line of ml file
void validate_identifier(const char *line, bool is_function, const char *translated_filename); // Prototype for function to validate identifier names
void process_statements(char *line, FILE *C_file, bool is_function, bool *has_main, bool *printed, double arguments[], int argument_length, const char *translated_filename); // Prototype for function to process all ml statements
void insert_function(const char *line, FILE *C_file, const char *translated_filename); // Prototype for function to translate ml functions to C functions
void process_expression(char *line, FILE *C_file, char *assignment_pointer, bool is_function, bool *is_main, bool *printed, int argument_length, const char *translated_filename); // Prototype for function to translate expressions to C
void process_print(char *line, FILE *C_file, bool printed, const char *translated_filename); // Prototype for function to handle print statements
void compile_program(const char *execute_command, const char *new_filename); // Prototype for function to compile and execute new C program
bool validate_pathname(const char *ml_filename); // Prototype for function to validate the filename
void remove_files(const char *error_message, const char *filename, bool terminate); // Protoype for function to terminate the program when errors occur

int main(int argc, char *argv[])
{
    // Ensures the program has received the correct number of arguments
    if (argc < 2) {
        fprintf(stderr, "Usage: %s PATHNAME [ARGUMENTS]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Creates the translated filename
    char translated_name[SMALL_BUFFER];
    sprintf(translated_name, "ml-%i", getpid());

    // Copies the additional arguments for use in the program and creates a string to execute the compiled program
    double arguments[ARGUMENT_LENGTH];
    char execute_command[EXECUTION_LENGTH];
    sprintf(execute_command, "./%s", translated_name);
    char temp[KILOBYTE_BUFFER];
    if (argc > 2) {
        for (int i = 0; i < argc - 2; i++) {
            arguments[i] = atof(argv[i + 2]);
            sprintf(temp, " %f", arguments[i]);
            strcat(execute_command, temp);
        }
    }

    // Ensures the filename is a .ml file
    if (!validate_pathname(argv[1])) {
        fprintf(stderr, "! The file does not end in '.ml'.\n");
        exit(EXIT_FAILURE);
    }

    // Converts the ml program to a C program
    convert_to_c(argv[1], translated_name, arguments, sizeof(arguments) / sizeof(double));

    // Compiles and executes the translated C program
    compile_program(execute_command, translated_name);
}

void convert_to_c(const char *ml_filename, const char *new_filename, double arguments[], int argument_length)
{
    // Open the given filename for reading
    FILE *ml_file = fopen(ml_filename, "r");
    if (ml_file == NULL) {
        fprintf(stderr, "! The pathname '%s' could not be opened.\n", ml_filename);
        exit(EXIT_FAILURE);
    }
    // Open a new file for writing to hold the translated program
    char translated_filename[SMALL_BUFFER];
    sprintf(translated_filename, "%s.c", new_filename);
    FILE *C_file = fopen(translated_filename, "w");
    if (C_file == NULL) {
        remove_files("! A file could not be created.\n", new_filename, true);
    }

    // Ensures the stdio and stdlib libraries are available in the new program
    fputs("#include <stdio.h>\n#include <stdlib.h>\n\n", C_file);

    // Writes all the data from the given file to the new file
    char buffer[BUFSIZ];
    bool has_main = false;
    bool in_function = false;
    bool printed = false;
    while (fgets(buffer, sizeof(buffer), ml_file) != NULL) {
        // Skip the line if it begins with a comment, newline character, or null-byte
        if (buffer[0] == '#' || buffer[0] == '\n' || buffer[0] == '\0') {
            continue;
        }

        // Truncate the line at any comments or newline characters
        for (int i = 0, length = strlen(buffer); i < length; i++) {
            if (buffer[i] == '#' || buffer[i] == '\n') {
                buffer[i] = '\0';
                break;
            }
        }

        // Terminate the end of the function in the C file
        if (in_function && buffer[0] != '\t') {
            fputs("\n\treturn 0;\n}\n\n", C_file);
            in_function = false;
        }

        // Identify if the line is a function and process accordingly
        char *function = strstr(buffer, "function ");
        if (function != NULL) {
            // Ensure the 'function' keyword appears at the start
            if (buffer != function) {
                remove_files("! The 'function' keyword can only appear at the beginning of a line.\n", new_filename, true);
            }

            // Insert the function and continue with the rest of the lines
            insert_function(buffer, C_file, new_filename);
            in_function = true;
            printed = false;
            continue;
        }

        // Check the current line is valid
        process_line(buffer, in_function, has_main, new_filename);

        // Process the line depending on what it contains
        process_statements(buffer, C_file, in_function, &has_main, &printed, arguments, argument_length, new_filename);
    }
    // Creates the main function if it does not exist
    if (!has_main) {
        fputs("\nint main(int argc, char *argv[]) \n{\n", C_file);
    }
    fputs("\treturn 0;\n}", C_file);

    // Close both of the files to prevent read/write errors while executing the rest of the program
    fclose(ml_file);
    fclose(C_file);
}

void compile_program(const char *execute_command, const char *new_filename)
{
    // Compiles the program created
    char compile_command[SMALL_BUFFER];
    sprintf(compile_command, "cc -std=c11 -o %s %s.c", new_filename, new_filename);
    int compile_status = system(compile_command);
    if (compile_status != 0) {
        remove_files("! The program could not be compiled.\n", new_filename, true);
    }

    // Executes the program created
    int execute_status = system(execute_command);
    if (execute_status != 0 && execute_status != 256) {
        remove_files("! The program could not be executed.\n", new_filename, true);
    }
    
    // Removes all generated files
    remove_files("! The program could not be removed.\n", new_filename, false);
}

void process_statements(char *line, FILE *C_file, bool is_function, bool *has_main, bool *printed, double arguments[], int argument_length, const char *translated_filename)
{
    // Identify if the line has any assignment operators and replace them
    char *assignment = strstr(line, "<-");
    if (assignment != NULL) {
        process_expression(line, C_file, assignment, is_function, has_main, printed, argument_length, translated_filename);
        return;
    }

    // Identify if the line has any return statements and copy them over directly
    char *return_statement = strstr(line, "return ");
    if (return_statement != NULL && is_function) {
        fputs(line, C_file);
        fputs(";\n", C_file);
        return;
    }

    // If there are no more functions, initialise main (as functions have to be initialised first)
    if (!*has_main && !is_function) {
        *has_main = true;
        fputs("int main(int argc, char *argv[]) \n{\n", C_file);
        *printed = false;
    }
    
    // Identify if the line has a print statement and process it
    char *has_print = strstr(line, "print ");
    if (has_print != NULL && ((is_function && has_print == (line + 1)) || (!is_function && has_print == line))) {
        process_print(line, C_file, *printed, translated_filename);
        *printed = true;
        return;
    }

    // Identify function calls correctly
    if (strstr(line, "(") != NULL && strstr(line, ")") != NULL) {
        fputs("\t", C_file);
        fputs(line, C_file);
        fputs(";\n", C_file);
        return;
    }

    // Initialise the variable if it is just an identifier
    fputs("\tdouble ", C_file);
    validate_identifier(line, is_function, translated_filename);
    fputs(line, C_file);
    fputs(" = 0.0;\n", C_file);
}

void insert_function(const char *line, FILE *C_file, const char *translated_filename)
{
    // Initialise an array to hold the identifier name and loop over all characters in the line
    char identifier[MAX_IDENTIFIER_LENGTH + 1];
    int variable_count = 0;
    for (int i = strlen("function"), length = strlen(line); i < length; i++) {
        // Skip over separation characters in the line
        if (line[i] == ' ' || line[i] == '(' || line[i] == ')' || line[i] == ',') {
            continue;
        }

        // Copies the identifer name to the function call and adds a variable to the counter
        int position = 0;
        bool invalid = false;
        while (line[i] != ' ' && line[i] != '\n' && line[i] != '\0' && line[i] != ',' && line[i] != '(' && line[i] != ')') {
            // Ensures the identifier name is valid
            if (!islower(line[i]) || position >= MAX_IDENTIFIER_LENGTH) {
                invalid = true;
            }
            identifier[position++] = line[i++];
        }
        identifier[position] = '\0';
        variable_count++;

        // Terminate the program if the identifier is invalid
        if (invalid) {
            fprintf(stderr, "! The identifier %s is not valid. Identifiers should be a maximum of 12 characters and only consist of lowercase letters.\n", identifier);
            remove_files("", translated_filename, true);
        }

        // Writes the identifier to the C file, adjusting the syntax depending on the amount of identifiers
        if (variable_count == 1) {
            fputs("double ", C_file);
            fputs(identifier, C_file);
        } else if (variable_count == 2) {
            fputs("(double ", C_file);
            fputs(identifier, C_file);
        } else if (variable_count > 2) {
            fputs(", double ", C_file);
            fputs(identifier, C_file);
        }
    }
    
    // Initialises the parameters of the function to void if there are no parameters
    if (variable_count == 1) {
        fputs("(void", C_file);
    }

    // Adds ending syntax for C programs to the file
    fputs(") \n{\n", C_file);
}

void process_expression(char *line, FILE *C_file, char *assignment_pointer, bool is_function, bool *is_main, bool *printed, int argument_length, const char *translated_filename)
{
    // Replace the assignment operators
    *assignment_pointer = '=';
    *(assignment_pointer + 1) = ' ';

    // Validate any identifiers in the line
    validate_identifier(line, is_function, translated_filename);

    // Identify if the additional arguments are used in the program and copy them
    char *arg = strstr(line, "arg");
    char argument_number[3];
    if (arg != NULL) {
        // Ensure the argument is not in a function
        if (is_function) {
            remove_files("! Arguments cannot be used within functions.\n", translated_filename, true);
        }

        // Initialise main if not already defined
        if (!*is_main) {
            fputs("int main(int argc, char *argv[]) \n{\n", C_file);
            *is_main = true;
            *printed = false;
        }

        // Copy the argument number
        int position = 0;
        int i = 3;
        int index = 0;
        while (line[i] != '\0' && line[i] != '\n') {
            if (line[i] < '0' || line[i] > '9') {
                i++;
                continue;
            }
            if (line[i] == '=') {
                index = i;
            }
            argument_number[position++] = line[i++];
        }
        argument_number[position] = '\0';
        line[index + 1] = '\0';

        // Ensure that an appropriate amount of argument identifiers has been given
        if (atoi(argument_number) > argument_length) {
            remove_files("! An argument in the file exceeds the given arguments and cannot be inserted.\n", translated_filename, true);
        }

        // Write the argument identifiers with their values to the C file 
        char argument_input[SMALL_BUFFER];
        if (is_function || *is_main) {
            fputs("\t", C_file);
        }
        sprintf(argument_input, "double %s = atof(argv[%i]);\n", line, atoi(argument_number));
        fputs(argument_input, C_file);
        return;
    }

    // If the expression involves a function call, make sure it is in a function
    if (strstr(line, "(") != NULL && strstr(line, ")") != NULL) {
        if (!is_function && !*is_main) {
            fputs("int main(int argc, char *argv[]) \n{\n", C_file);
            *is_main = true;
            *printed = false;
        }
    }

    // If the identifier is in a function (including the main function), correct the syntax
    if (is_function || *is_main) {
        fputs("\t", C_file);
    }
    // Write the line to the C file with the converted assignment operator
    fputs("double ", C_file);
    fputs(line, C_file);
    fputs(";\n", C_file);
}

void process_print(char *line, FILE *C_file, bool printed, const char *translated_filename)
{
    // Loop through all characters in the line to extract expressions
    int position = 0;
    char expression[KILOBYTE_BUFFER];
    int i = strlen("print ");
    while (line[i] != '\n' && line[i] != '\0') {
        if (line[i] == ' ') {
            i++;
            continue;
        }
        expression[position++] = line[i++];
    }
    expression[position] = '\0';

    // Ensures the print statement is not empty
    if (strlen(expression) == 0) {
        remove_files("! The print function requires and only accepts a single argument.\n", translated_filename, true);
    }

    // Write the print statement to the C file
    fputs("\t", C_file);
    if (!printed) {
        fputs("double ", C_file);
    }
    fputs("temporary_value = ", C_file);
    fputs(expression, C_file);
    fputs(";\n", C_file);

    // Creates general printing conditional logic to print integers and floats correctly
    fputs("\tif (temporary_value == (int) temporary_value) {\n\t\tprintf(\"%i\\n\", (int) temporary_value);\n\t}\n", C_file);
    fputs("\telse {\n\t\tprintf(\"%6f\\n\", temporary_value);\n\t}\n\n", C_file);
}

void process_line(const char *line, bool is_function, bool has_main, const char *translated_filename)
{
    // Terminate the program if the line is not left aligned
    if (!is_function && line[0] == '\t') {
        remove_files("! All lines in the program must be left aligned.\n", translated_filename, true);
    }

    // Terminate the program if the line does not begin with a lowercase letter
    if ((!is_function && !islower(line[0])) || (is_function && !islower(line[1]))) {
        remove_files("! The line begins with an invalid character.\n", translated_filename, true);
    }

    // Terminate execution if the main function has already been declared
    if (is_function && has_main) {
        remove_files("! Functions must be declared before they are called.\n", translated_filename, true);
    }

    // Terminate execution if a return statement is found outside a function
    char *return_statement = strstr(line, "return");
    if (return_statement != NULL && (!is_function || return_statement != (line + 1))) {
        remove_files("! Return statements can only be located inside of functions and cannot be used as an identifier.\n", translated_filename, true);
    }
}

void validate_identifier(const char *line, bool is_function, const char *translated_filename)
{
    // Ensure the identifier is valid
    char identifier[MAX_IDENTIFIER_LENGTH + 1];
    int length = strlen(line);
    int i = 0;

    while (i < length) {
        // Skip whitespace and tabs
        while (i < length && (isspace(line[i]) || line[i] == '\t')) {
            i++;
        }

        // Check if we're at an operator or other non-identifier character
        if (strchr("=+-*/(),", line[i]) != NULL) {
            i++;
            continue;
        }

        // Extract identifier
        int position = 0;
        while (i < length && !isspace(line[i]) && strchr("=+-*/(),", line[i]) == NULL) {
            if (position >= MAX_IDENTIFIER_LENGTH) {
                remove_files("! Invalid identifier. Identifiers can only be a maximum of 12 characters.\n", translated_filename, true);
            }
            identifier[position++] = line[i++];
        }
        identifier[position] = '\0';

        // Check identifier to see if it is a number
        bool is_number = true;
        if (position > 0) {
            for (int j = 0; j < position; j++) {
                if (identifier[j] == '.') continue;
                if (!isdigit(identifier[j])) is_number = false;
            }
        }
        if (is_number) {
            return;
        }
        
        // Validate identifier
        if (position > 0) {
            if (strncmp(identifier, "arg", 3) == 0) {
                // Validate arg0, arg1, etc.
                for (int j = 3; j < position; j++) {
                    if (!isdigit(identifier[j])) {
                        remove_files("! Invalid argument identifier. Arguments should be in the form arg{number}.\n", translated_filename, true);
                    }
                }
            } else {
                // Validate regular identifier
                for (int j = 0; j < position; j++) {
                    if (!islower(identifier[j])) {
                        remove_files("! Invalid identifier. Identifiers should only consist of lowercase letters.\n", translated_filename, true);
                    }
                }
            }
        }
    }
}

bool validate_pathname(const char *ml_filename)
{
    int length = strlen(ml_filename);
    // Check that the filename extension is '.ml'
    if (ml_filename[length - 3] == '.' && ml_filename[length - 2] == 'm' && ml_filename[length - 1] == 'l') {
        return true;
    }
    return false;
}

void remove_files(const char *error_message, const char *filename, bool terminate)
{
    // Remove the created programs
    char remove_command[SMALL_BUFFER];
    sprintf(remove_command, "rm -f %s*", filename);
    int removed = system(remove_command);
    if (removed != 0) {
        terminate = true;
    }

    // Print the error message and terminate the program execution
    if (terminate) {
        fprintf(stderr, "%s", error_message);
        exit(EXIT_FAILURE);
    }
}