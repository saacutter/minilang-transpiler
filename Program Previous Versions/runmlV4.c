#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool validate_pathname(const char name[]); // Prototype for function to validate the filename
void convert_to_c(const char name[]); // Prototype for function to convert ml program to C
void compile_program(const char execute_command[]); // Prototype for function to compile and execute new C program
void insert_function(const char *line, FILE *C_file); // Prototype for function to translate ml functions to C functions
void add_expression(char *line, FILE *C_file, char *pointer, bool is_function); // Prototype for function to translate expressions to C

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
            strcat(execute_command, " ");
            strcat(execute_command, argv[i]);
        }
    }

    // Ensures the filename is a .ml file
    if (!validate_pathname(argv[1])) {
        fprintf(stderr, "The file does not end in '.ml'.\n");
        exit(2);
    }

    convert_to_c(argv[1]);

    compile_program(execute_command);

    return 0;
}

void convert_to_c(const char name[])
{
    // Open the given filename for reading
    FILE *ml_file = fopen(name, "r");
    if (ml_file == NULL) {
        fprintf(stderr, "The pathname '%s' could not be opened.\n", name);
        exit(3);
    }
    // Open a new file for writing to hold the translated program
    FILE *C_file = fopen("ml-translated.c", "w");
    if (C_file == NULL) {
        fprintf(stderr, "A file could not be created.\n");
        fclose(ml_file);
        exit(4);
    }

    // Ensures the stdio library is available in the new program
    fputs("#include <stdio.h>\n#include <stdlib.h>\n\n", C_file);

    // Writes all the data from the given file to the new file
    char buffer[BUFSIZ];
    bool has_contents = false;
    while (fgets(buffer, sizeof(buffer), ml_file) != NULL) {
        has_contents = true;

        // Skip the line if the first character is a comment, newline, or terminating character
        if (buffer[0] == '#' || buffer[0] == '\n' || buffer[0] == '\0') {
            continue;
        }

        // Identify if the line has any assignment characters and replace them
        char *equals = strstr(buffer, "<-");
        if (equals != NULL) {
            add_expression(buffer, C_file, equals, false);
            continue;
        }

        // Identify if the line is a function and process accordingly
        if (strstr(buffer, "function") != NULL) {
            insert_function(buffer, C_file);
            while (fgets(buffer, sizeof(buffer), ml_file)[0] == '\t') {
                // Identify if the current line has an assignment and replace them
                char *equals = strstr(buffer, "<-");
                if (equals != NULL) {
                    add_expression(buffer, C_file, equals, true);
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

        fputs(buffer, C_file);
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
    int compiled = system("cc ml-translated.c -o ml");
    if (compiled != 0) {
        fprintf(stderr, "! The program could not be compiled.\n");
        exit(6);
    }

    // Executes the program created
    int executed = system(execute_command);
    if (executed != 0 && executed != 256) {
        fprintf(stderr, "! The program could not be executed.\n");
        exit(7);
    }
    
    // TURNED OFF FOR DEBUG ONLY
    /*
    // Removes the program file
    int remove_program = system("rm temp.c");
    if (remove_program != 0) {
        fprintf(stderr, "! The program could not be removed.\n");
        exit(8);
    }
    */

    // Removes the executable file
    int remove_executable = system("rm ml");
    if (remove_executable != 0) {
        fprintf(stderr, "! The executable could not be removed.\n");
        exit(9);
    }
}

bool validate_pathname(const char name[])
{
    // Loop over the pathname, starting from the back
    int i = strlen(name) - 1;
    while (name[i] != '/') { // Stops when it reaches a '/' character indicating it has gone beyond the filename
        if (name[i] == '.') {
            if (name[i + 1] == 'm' && name[i + 2] == 'l') { // Checks to see if the file extension is an ml file
                return true;
            }
        }
        i--;
    }
    return false;
}

void insert_function(const char *line, FILE *C_file)
{
    // Initialise an array to hold the line 
    char function_call[23];

    // Initialise an array to hold the identifier name and loop over all characters in the line
    char identifier[13];
    int variable_count = 0;
    for (int i = 8; i < strlen(line); i++) {
        // Skip over whitespace in the line
        if (line[i] == ' ') {
            continue;
        }

        // Copies the identifer name to the function call and adds a variable to the counter
        int position = 0;
        while (line[i] != ' ' && line[i] != '\n' && line[i] != '\0') {
            identifier[position++] = line[i++];
            // Ensures the identifier name is valid
            if (position > 12) {
                fprintf(stderr, "! The variable identifier %s is invalid.\n", identifier);
                exit(10);
            }
        }
        identifier[position] = '\0';
        variable_count++;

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

void add_expression(char *line, FILE *C_file, char *pointer, bool is_function)
{
    // Initialise variable to point across the line
    char *index = line;

    // Loop over the line until the pointer is at the '<-' character and replace them
    for (int i = 0; i < strlen(line); i++) {
        if (index == pointer) {
            line[i] = '=';
            line[i + 1] = ' ';
            break;
        }
        index++;
    }

    // Terminate the line at the newline character for consistent syntax
    line[strlen(line) - 1] = '\0';

    // Append the line to the C file with the converted variable
    if (is_function) {
        fputs("\t", C_file);
    }
    fputs("double ", C_file);
    fputs(line, C_file);
    fputs(";\n", C_file);
}
