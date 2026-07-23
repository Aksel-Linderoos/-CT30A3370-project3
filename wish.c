#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>

#define ERROR_MESSAGE "An error has occurred\n"

void cd (char **arguments);
char ** parseArguments(char *args);
pid_t runProgramFromPath (char** arguments, char **paths, char *fileName);
char ** setPath(char **arguments, char **paths);
void freePathsAndArguments (char ** array);

int main (int argc, char * argv[]) {
    if (argc > 2) {
        write(STDERR_FILENO, ERROR_MESSAGE, strlen(ERROR_MESSAGE));
        exit(1);
    }


    char **paths = malloc(2 * sizeof(char*));  //A array for the search path for the shell
    char *path = malloc(7);
    strcpy(path, "/bin/");                     // At default the shell searches /bin for its programs
    paths[0] = path;
    paths[1] = NULL;                           // paths array is NULL ending for ease of use at looping through
    char *fileName = NULL;
    char *outputFileName = NULL;
    FILE * file = NULL;
    int nread = 0;


    if (argc > 1) {                            // Checking if wish is ran with more than one argument so that it is used in batch mode
        char *fileName = argv[1];
        if ((file = fopen(fileName, "r")) == NULL) {
            write(STDERR_FILENO, ERROR_MESSAGE, strlen(ERROR_MESSAGE));
            exit(1);
        }
    }

    while (nread != -1) {

        char * input = NULL;
        size_t size = 0;
        char currentDirectory [1024];

        if (argc == 1) {    // If the program is in interactive mode it takes input from stdin
            getcwd(currentDirectory, sizeof(currentDirectory));
            printf("%s$ ", currentDirectory);
            nread = getline(&input, &size, stdin);
        }

        if (argc > 1) {     // If the program is in batch mode it takes input from the given file
            nread = getline(&input, &size, file);
            if (nread == -1) {
                free(input);
                continue;
            }
        }

        if (strcmp(input, "\n") == 0) {
            free(input);
            continue;
        }
        


        pid_t pids[64] = {0};     // Array for storing all the parallel processes
        int numOfPids = 0;  // Storing the number of parallel processes
        char * cmdSeparator;
        char * cmdString = strtok_r(input, "&", &cmdSeparator); // Parsing the different commands for parallel execution

        while (cmdString != NULL) {
            if (strchr(cmdString, '>') != NULL) {  // Checking if user wants the output to be in stdout or in a file
                strtok(cmdString, ">");
                char *outputFileName = strtok(NULL, " \t\n");
            }
            
            char ** arguments = parseArguments(cmdString);  // Array for the arguments in a single command

            if (strcmp(arguments[0], "cd") == 0) {
                cd(arguments);
            }
            else if(strcmp(arguments[0], "path") == 0) {
                paths = setPath(arguments, paths);
            }
            else if (strcmp(arguments[0], "exit") == 0) {
                free(input);
                freePathsAndArguments(paths);
                freePathsAndArguments(arguments);
                exit(0);
            }
            else {
                pid_t pid = runProgramFromPath(arguments, paths, outputFileName);
                if (pid > 0) {
                    pids[numOfPids] = pid;
                    numOfPids ++;
                }
            }
            cmdString = strtok_r(NULL, "&", &cmdSeparator);
            freePathsAndArguments(arguments);
        }
        free(input);
        for (int i = 0; i < numOfPids; i++) {  // Looping through all the parallel processes and waiting for them to finnish
            int status = 0; 
            waitpid(pids[i], &status, 0);
        }
        
    }
    fclose(file);
    freePathsAndArguments(paths);
}


void cd(char **arguments) {
    if (arguments[1] == NULL || arguments[2] != NULL) {
        write(STDERR_FILENO, ERROR_MESSAGE, strlen(ERROR_MESSAGE));
        return;
    }
    if (chdir(arguments[1]) == -1) {
        write(STDERR_FILENO, ERROR_MESSAGE, strlen(ERROR_MESSAGE)); 
        return;
    }
}


//Function for running the non in-built commands from path. fileName is NULL if the user didn't give the command a output file
pid_t runProgramFromPath (char** arguments, char **paths, char * fileName) {
    pid_t pid = fork(); // Start a parallel process
    if (pid == 0) {
        if (fileName != NULL) {
            int fd = open(fileName, O_WRONLY | O_CREAT | O_TRUNC, 0666);
            if (fd == -1) {
                write(STDERR_FILENO, ERROR_MESSAGE, strlen(ERROR_MESSAGE));
                exit(1);
            }
            if (dup2(fd, STDOUT_FILENO) < 0) {
                write(STDERR_FILENO, ERROR_MESSAGE, strlen(ERROR_MESSAGE));
                exit(1);
            }
            close(fd);
        }

        int i = 0;
        char *path = paths[i];
        char programPath[1024];
        while (path != NULL) {  //Checking thorugh all the search paths of the shell
            if (arguments[0][0] == '/') { // Check if given command is a absolute path
                strcpy(programPath, arguments[0]);
            }
            else {
                snprintf(programPath, sizeof(programPath), "%s%s", path, arguments[0]);
            }
            if (access(path, X_OK) == 0) {
                execv(programPath, arguments);
            }
            i ++ ;
            path = paths[i];
        }
        write(STDERR_FILENO, ERROR_MESSAGE, strlen(ERROR_MESSAGE));
        exit(1);
    }
    return pid;
}

// Function to take a string a parse its different arguments and add them to an array
char ** parseArguments(char *args) {
    char **array = malloc(sizeof(char*));
    int i = 0;
    char *argument = strtok(args, " \t\n");
    while (argument != NULL) {
        array[i] = strdup(argument);
        i ++;
        char **temp = realloc(array, (i + 1) * sizeof(char*));
        if (temp == NULL) {
            write(STDERR_FILENO, ERROR_MESSAGE, strlen(ERROR_MESSAGE));
            free(array);
            return NULL;
        }
        array = temp;
        argument = strtok(NULL, " \t\n");
    }
    array[i] = NULL;
    return array;
    
}

// Function for setting the search path of the shell
char ** setPath(char **arguments, char **paths) {
    freePathsAndArguments(paths);   // Free old path before overriding to avoid getting lost
    paths = malloc(sizeof(char*));
    int i = 1;
    while (arguments[i] != NULL) {
        char ** temp = realloc(paths, (i + 1) * sizeof(char*));
        if (temp == NULL) {
            write(STDERR_FILENO, ERROR_MESSAGE, strlen(ERROR_MESSAGE));
            freePathsAndArguments(paths);
            exit(1);
        }
        paths = temp;
        size_t len = strlen(arguments[i]);
        char * newPath = malloc(len + 2);
        snprintf(newPath, len + 2, "%s/", arguments[i]);
        paths[i - 1] = newPath;
        i ++;
    }
    paths[i - 1] = NULL;
    return paths;
}

//Function for clearing the memory for arrays used in program
void freePathsAndArguments (char ** array) {
    if (array == NULL) return;

    int i = 0;
    while (array[i] != NULL) {
        free(array[i]);
        i ++;
    }
    free(array);
}