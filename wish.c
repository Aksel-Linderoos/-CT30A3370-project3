#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>

void cd (char *dirName);
char ** parseArguments(char *args);
pid_t runProgramFromPath (char** arguments, char **paths, char *fileName);
char ** setPath(char **arguments, char **paths);

int main (int argc, char * argv[]) {

    char **paths = malloc(2 * sizeof(char*));
    char *path = malloc(6);
    strcpy(path, "/bin/");
    paths[0] = path;
    paths[1] = NULL;
    char *fileName = NULL;
    int size;
    FILE * file = NULL;
    int nread = 0;


    if (argc > 1) {
        char *fileName = argv[1];
        if ((file = fopen(fileName, "r")) == NULL) {
            perror("Failed to open input file");
            exit(1);
        }
    }

    while (nread != -1) {

        
        size_t size = 0;
        char currentDirectory [1024];
        strcpy(currentDirectory, getcwd(currentDirectory, sizeof(currentDirectory)));
        printf("%s$ ", currentDirectory);
        char * userInput;

        if (argc == 1) {
            nread = getline(&userInput, &size, stdin);
        }

        if (argc > 1) {
            nread = getline(&userInput, &size, file);
        }
        
        

        pid_t pids[64];
        int numOfPids = 0;
        char * cmdSeparator;
        char * cmdString = strtok_r(userInput, "&", &cmdSeparator);

        while (cmdString != NULL) {
            if (strchr(cmdString, '>') != NULL) {
                strtok(cmdString, ">");
                fileName = strtok(NULL, " \n");
            }

            char ** arguments = parseArguments(cmdString);

            if (strcmp(arguments[0], "cd") == 0) {
                cd(arguments[1]);
            }
            else if(strcmp(arguments[0], "path") == 0) {
                paths = setPath(arguments, paths);
            }
            else if (strcmp(arguments[0], "exit") == 0) {
                free(userInput);
                exit(0);
            }
            else {
                pid_t pid = runProgramFromPath(arguments, paths, fileName);
                pids[numOfPids];
                numOfPids ++;
            }
            free(arguments);
            cmdString = strtok_r(NULL, "&", &cmdSeparator);
        }

        for (int i = 0; i < numOfPids; i++) {
            int status; 
            waitpid(pids[i], &status, 0);
        }
        
    }
}


void cd(char *args) {
    if (chdir(args) == -1) {
        perror("Error changing directory");
    }
}

pid_t runProgramFromPath (char** arguments, char **paths, char * fileName) {
    pid_t pid = fork();
    if (pid == 0) {
        if (fileName != NULL) {
            int fd = open(fileName, O_WRONLY | O_CREAT | O_TRUNC, 0666);
            if (fd == -1) {
                perror("Failed to open file");
                exit(1);
            }
            if (dup2(fd, STDOUT_FILENO) < 0) {
                perror("Failed to redirect stdout");
                exit(1);
            }
            close(fd);
        }

        int i = 0;
        char *path = paths[i];
        while (path != NULL) {
            strcat(path, arguments[0]);
            if (access(path, X_OK) == 0) {
                execv(path, arguments);
            }
            i ++ ;
            path = paths[i];
        }
        
        perror("Unable to find command");
        exit(1);
    }
    return pid;
}


char ** parseArguments(char *args) {
    char **array = malloc(sizeof(char*));
    int position = 0;
    char *argument = strtok(args, " \n");
    while (argument != NULL) {
        array[position] = argument;
        position ++;
        char **temp = realloc(array, (position + 1) * sizeof(char*));
        if (temp == NULL) {
            perror("Realloc failed");
            free(array);
            return NULL;
        }
        array = temp;
        argument = strtok(NULL, " \n");
    }
    array[position] = NULL;
    return array;
    
}

char ** setPath(char **arguments, char **paths) {
    int i = 1;
    while (arguments[i] != NULL) {
        paths = realloc(paths, i * sizeof(char*) + 1);
        char * newPath = malloc(64);
        strcpy(newPath, arguments[i]);
        strcat(newPath, "/");
        paths[i - 1] = newPath;
        i ++;
    }
    paths[i - 1] = NULL;
    return paths;
}