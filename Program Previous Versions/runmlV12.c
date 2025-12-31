#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void convert_to_c(const char *name, double arguments[], int argument_length); // Prototype for function to convert ml program to C
void process_line(const char *line, bool is_function, bool has_main); // Prototype for function to error check each line of ml file
void valid_identifier(const char *line, bool is_function); // Prototype for function to validate identifier names
void process_statements(char *line, FILE *C_file, bool is_function, bool *has_main, bool *printed, double arguments[], int argument_length); // Prototype for function to process all ml statements
void insert_function(const char *line, FILE *C_file); // Prototype for function to translate ml functions to C functions
void process_expression(char *line, FILE *C_file, char *assignment_pointer, bool is_function, bool *is_main, bool *printed); // Prototype for function to translate expressions to C
bool process_print(char *line, FILE *C_file, bool printed); // Prototype for function to handle print statements
void compile_program(); // Prototype for function to compile and execute new C program
bool validate_pathname(const char *name); // Prototype for function to validate the filename

int main(int argc, char *argv[])
{
    // Ensures the program has received the correct number of arguments
    if (argc < 2) {
        fprintf(stderr, "Usage: %s PATHNAME [ARGUMENTS]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Copies the additional arguments for use in the program
    double arguments[argc - 2];
    if (argc > 2) {
        for (int i = 0; i < argc - 2; i++) {
            arguments[i] = atof(argv[i + 2]);
        }
    }

    // Ensures the filename is a .ml file
    if (!validate_pathname(argv[1])) {
        fprintf(stderr, "! The file does not end in '.ml'.\n");
        exit(EXIT_FAILURE);
    }

    // Converts the ml program to a C program
    convert_to_c(argv[1], arguments, sizeof(arguments) / sizeof(double));

    // Compiles and executes the translated C program
    compile_program();
}

void convert_to_c(const char *name, double arguments[], int argument_length)
{
    // Open the given filename for reading
    FILE *ml_file = fopen(name, "r");
    if (ml_file == NULL) {
        fprintf(stderr, "! The pathname '%s' could not be opened.\n", name);
        exit(EXIT_FAILURE);
    }
    // Open a new file for writing to hold the translated program
    FILE *C_file = fopen("ml-translated.c", "w");
    if (C_file == NULL) {
        fprintf(stderr, "! A file could not be created.\n");
        fclose(ml_file);
        exit(EXIT_FAILURE);
    }

    // Ensures the stdio library is available in the new program
    fputs("#include <stdio.h>\n\n", C_file);

    // Writes all the data from the given file to the new file
    char buffer[BUFSIZ];
    bool has_main = false;
    bool in_function = false;
    bool has_contents = false;
    bool printed = false;
    while (fgets(buffer, sizeof(buffer), ml_file) != NULL) {
        has_contents = true;

        // Skip the line if it begins with a comment, newline character, or null-byte
        if (buffer[0] == '#' || buffer[0] == '\n' || buffer[0] == '\0') {
            continue;
        }

        // Truncate the line at any comments or newline characters
        for (int i = 0; i < strlen(buffer); i++) {
            if (buffer[i] == '#' || buffer[i] == '\n') {
                buffer[i] = '\0';
                break;
            }
        }

        // Terminate the end of the function in the C file
        if (in_function && buffer[0] != '\t') {
            fputs("\treturn 0;\n}\n\n", C_file);
            in_function = false;
        }

        // Identify if the line is a function and process accordingly
        char *function = strstr(buffer, "function");
        if (function != NULL) {
            // Ensure the 'function' keyword appears at the start
            if (buffer != function) {
                fprintf(stderr, "! The 'function' keyword can only appear at the beginning of a line.\n");
                exit(EXIT_FAILURE);
            }

            // Insert the function and continue with the rest of the lines
            insert_function(buffer, C_file);
            in_function = true;
            printed = false;
            continue;
        }

        // Check the current line is valid
        process_line(buffer, in_function, has_main);

        // Process the line depending on what it contains
        process_statements(buffer, C_file, in_function, &has_main, &printed, arguments, argument_length);
    }
    // Creates the main function if it does not exist
    if (!has_main) {
        fputs("\nint main(void) \n{\n\t;\n", C_file);
    }
    fputs("}", C_file);

    // Close both of the files to prevent read/write errors while executing the rest of the program
    fclose(ml_file);
    fclose(C_file);

    // Check to make sure the given file is not empty, and halt execution to prevent errors
    if (!has_contents) {
        fprintf(stderr, "! The .ml file %s was empty.\n", name);
        exit(EXIT_FAILURE);
    }
}

void compile_program()
{
    // Compiles the program created
    int compile_status = system("cc ml-translated.c -o ml");
    if (compile_status != 0) {
        fprintf(stderr, "! The program could not be compiled.\n");
        exit(EXIT_FAILURE);
    }

    // Executes the program created
    int execute_status = system("./ml");
    if (execute_status != 0 && execute_status != 256) {
        fprintf(stderr, "! The program could not be executed.\n");
        exit(EXIT_FAILURE);
    }
    
    // Removes the program file
    int remove_source = system("rm ml-translated.c");
    if (remove_source != 0) {
        fprintf(stderr, "! The program could not be removed.\n");
        exit(EXIT_FAILURE);
    }

    // Removes the executable file
    int remove_executable = system("rm ml");
    if (remove_executable != 0) {
        fprintf(stderr, "! The executable could not be removed.\n");
        exit(EXIT_FAILURE);
    }
}

void process_statements(char *line, FILE *C_file, bool is_function, bool *has_main, bool *printed, double arguments[], int argument_length)
{
    // Identify if the line has any assignment operators and replace them
    char *assignment = strstr(line, "<-");
    if (assignment != NULL) {
        process_expression(line, C_file, assignment, is_function, has_main, printed);
        return;
    }

    // Identify if the line has any return statements and copy them over directly
    char *return_statement = strstr(line, "return ");
    if (return_statement != NULL && is_function) {
        // ADD LOGIC TO ENSURE IT IS NOT USED AS AN IDENTIFIER NAME
        fputs(line, C_file);
        fputs(";\n", C_file);
        return;
    }

    // If there are no more functions, initialise main (as functions have to be initialised first)
    if (!*has_main && !is_function) {
        *has_main = true;
        fputs("int main(void) \n{\n", C_file);
        *printed = false;
    }

    // Identify if the additional arguments are used in the program and copy them
    char *arg = strstr(line, "arg");
    if (arg != NULL && strstr(line, "print") == NULL) {
        // Ensure the argument identifier has a number attached to it
        if (line[3] >= '0' && line[3] <= '9' && (line[4] == ' ' || line[4] == '\n' || line[4] == '\0')) {
            int number = line[3] - '0';

            // Ensure that an appropriate amount of argument identifiers has been given
            if (number > (argument_length - 1)) {
                fprintf(stderr, "! An argument in the file exceeds the given arguments and cannot be inserted.\n");
                exit(EXIT_FAILURE);
            }

            // Write the argument identifiers with their values to the C file 
            char argument_input[50];
            if (is_function || *has_main) {
                fputs("\t", C_file);
            }
            sprintf(argument_input, "double %s = %f;\n", line, arguments[number]);
            fputs(argument_input, C_file);
            return;
        }
    }
    
    // Identify if the line has a print statement and process it
    char *has_print = strstr(line, "print");
    if (has_print != NULL) {
        *printed = process_print(line, C_file, *printed);
        return;
    }

    // Initialise the variable if it is just an identifier
    fputs("\tdouble ", C_file);
    valid_identifier(line, is_function);
    fputs(line, C_file);
    fputs(" = 0.0;\n", C_file);
}

void insert_function(const char *line, FILE *C_file)
{
    // Initialise an array to hold the identifier name and loop over all characters in the line
    char identifier[13];
    int variable_count = 0;
    for (int i = strlen("function"); i < strlen(line); i++) {
        // Skip over separation characters in the line
        if (line[i] == ' ' || line[i] == '(' || line[i] == ')' || line[i] == ',') {
            continue;
        }

        // Copies the identifer name to the function call and adds a variable to the counter
        int position = 0;
        bool invalid = false;
        while (line[i] != ' ' && line[i] != '\n' && line[i] != '\0' && line[i] != ',' && line[i] != '(' && line[i] != ')') {
            // Ensures the identifier name is valid
            if (!islower(line[i]) || position >= 12) {
                invalid = true;
            }
            identifier[position++] = line[i++];
        }
        identifier[position] = '\0';
        variable_count++;

        // Terminate the program if the identifier is invalid
        if (invalid) {
            fprintf(stderr, "! The identifier %s is not valid. Identifiers should be a maximum of 12 characters and only consist of lowercase letters.\n", identifier);
            exit(EXIT_FAILURE);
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

void process_expression(char *line, FILE *C_file, char *assignment_pointer, bool is_function, bool *is_main, bool *printed)
{
    // Replace the assignment operators
    *assignment_pointer = '=';
    *(assignment_pointer + 1) = ' ';

    valid_identifier(line, is_function);

    // Remove whitespace at end of line
    int index = strlen(line);
    while (line[index - 1] == ' ') {
        index--;
    }
    line[index] = '\0';

    // If the expression involves a function call, make sure it is in a function
    if (strstr(line, "(") != NULL && strstr(line, ")") != NULL) {
        if (!is_function && !*is_main) {
            fputs("int main(void) \n{\n", C_file);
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

bool process_print(char *line, FILE *C_file, bool printed)
{
    // Initialise flag to see if a function is being called or something is being printed
    bool print = true;

    // Identify if the print function is being called or if it is another function call
    if (line[4] == 't' && line[5] != ' ') {
        print = false;
    }

    // Execute if the print function is called
    if (print) {
        // Loop through all characters in the line to extract expressions and translate them into C
        int position = 0;
        char expression[1000];
        int i = 6;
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
            fprintf(stderr, "! The print function requires and only accepts a single argument.\n");
            exit(EXIT_FAILURE);
        }

        // Write the function to the C file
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

    // Copy the line to the C file directly if it is a function call
    else {
        fputs("\t", C_file);
        fputs(line, C_file);
        fputs(";\n", C_file);
    }
    return print;
}

void process_line(const char *line, bool is_function, bool has_main)
{
    // Terminate the program if the line is not left aligned
    if (!is_function && line[0] == '\t') {
        fprintf(stderr, "! All lines in the program must be left aligned.\n");
        exit(EXIT_FAILURE);
    }

    // Terminate the program if the line does not begin with a lowercase letter
    if ((!is_function && !islower(line[0])) || (is_function && !islower(line[1]))) {
        fprintf(stderr, "! The line begins with an invalid character.\n");
        exit(EXIT_FAILURE);
    }

    // Terminate execution if the main function has already been declared
    if (is_function && has_main) {
        fprintf(stderr, "! Functions must be declared before they are called.\n");
        exit(EXIT_FAILURE);
    }

    // Terminate execution if a return statement is found outside a function
    char *return_statement = strstr(line, "return");
    if (!is_function && return_statement == line && *(return_statement + 7) != ' ') {
        fprintf(stderr, "! Return statements can only be located inside of functions.\n");
        exit(EXIT_FAILURE);
    }
}

void valid_identifier(const char *line, bool is_function)
{
    // Ensure the identifier is valid
    char *identifier = malloc(sizeof(char) * 13);
    int position = 0;
    bool invalid = false;
    for (int i = 0; i < strlen(line); i++) {
        // Skip if any of the characters is a tab character (only applicable to identifiers in functions)
        if (is_function && line[i] == '\t') {
            continue;
        }

        // Break when the identifier stops
        if (line[i] == ' ' || line[i] == '=' || line[i] == '#') {
            break;
        }
        identifier[position++] = line[i];

        // Terminate the program if the identifier is invalid
        if (!islower(line[i]) || position >= 12) {
            invalid = true;
        }
    }
    identifier[position] = '\0';

    // Terminate the program if the indentifier is invalid
    if (invalid) {
        fprintf(stderr, "! The identifier '%s' is not valid. Identifiers should be a maximum of 12 characters and only consist of lowercase letters.\n", identifier);
        exit(EXIT_FAILURE);
    }
}

bool validate_pathname(const char *name)
{
    int length = strlen(name);
    // Check that the filename extension is '.ml'
    if (name[length - 3] == '.' && name[length - 2] == 'm' && name[length - 1]) {
        return true;
    }
    return false;
}