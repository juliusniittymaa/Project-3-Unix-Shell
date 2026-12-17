#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>

//these are the folders where programs are searched from and at the start only /bin
char path[100][1000] = {"/bin"};
int path_count = 1;


//this prints an error message to stderr
void print_error(char *message) {
    write(STDERR_FILENO, message, strlen(message));
}


//this finds a program and starts it
void run_program(char *args[], char *file) {
    char program[3000];
    int found = 0;

    //this will try every folder in the path until the program is located
    for (int i = 0; i < path_count; i++) {
        snprintf(program, 3000, "%s/%s", path[i], args[0]);
        if (access(program, X_OK) == 0) {
            found = 1;
            break;
        }
    }

    if (found == 0) {
        print_error("An error has occurred: command not found\n");
        return;
    }

    //fork makes a copy of this process
    //the copy is called child
    int pid = fork();

    if (pid < 0) {
        print_error("An error has occurred: fork failed\n");
        return;
    }

    //Pid is 0 only in the child
    if (pid == 0) {
        if (file != NULL) {
            int fd = open(file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd < 0) {
                print_error("An error has occurred: cannot open output file\n");
                _exit(1);
            }

            //2 is error output and 1 is normal output
            //both go to the file
            if (dup2(fd, 1) < 0) {
                print_error("An error has occurred: redirection failed\n");
                _exit(1);
            }
            if (dup2(fd, 2) < 0) {
                print_error("An error has occurred: redirection failed\n");
                _exit(1);
            }
        }

        //child turns into the program
        //the lines after execv only run if it fails
        execv(program, args);
        print_error("An error has occurred: cannot run command\n");
        _exit(1);
    }
}



//this splits one command into words and runs it
void run_command(char *command) {
    char *args[100];
    int count = 0;
    char *file = NULL;   //this is the output file if > is used

    //looks for >
    char *sign = strchr(command, '>');
    if (sign != NULL) {
        //end the command where the > is
        //the file name comes after it
        *sign = '\0';
        char *after = sign + 1;

        if (strchr(after, '>') != NULL) {
            print_error("An error has occurred: too many > signs\n");
            return;
        }

        file = strtok(after, " \t\n");
        if (file == NULL) {
            print_error("An error has occurred: no output file\n");
            return;
        }

        char *extra = strtok(NULL, " \t\n");
        if (extra != NULL) {
            print_error("An error has occurred: too many output files\n");
            return;
        }
    }

    //splits the command into words
    char *word = strtok(command, " \t\n");
    while (word != NULL) {
        //the last place is needed for null
        if (count == 99) {
            print_error("An error has occurred: too many arguments\n");
            return;
        }
        args[count] = word;
        count++;
        word = strtok(NULL, " \t\n");
    }

    //the execv needs null after the last word
    args[count] = NULL;

    //if there were no words. It is only an error if there was a >
    if (count == 0) {
        if (file != NULL) {
            print_error("An error has occurred: no command before >\n");
        }
        return;
    }

    //this is built in command exit
    if (strcmp(args[0], "exit") == 0) {
        if (count > 1) {
            print_error("An error has occurred: exit takes no arguments\n");
            return;
        }
        exit(0);
    }

    //this is builtin command cd
    if (strcmp(args[0], "cd") == 0) {
        if (count != 2) {
            print_error("An error has occurred: cd takes one argument\n");
            return;
        }
        if (chdir(args[1]) != 0) {
            print_error("An error has occurred: cannot change directory\n");
        }
        return;
    }

    //this is built in command path
    //new folders replace the old ones
    if (strcmp(args[0], "path") == 0) {
        path_count = 0;
        for (int i = 1; i < count; i++) {
            snprintf(path[path_count], 1000, "%s", args[i]);
            path_count++;
        }
        return;
    }

    //if it was not a built in command so it is a program
    run_program(args, file);
}


int main(int argc, char *argv[]) {
    FILE *input = stdin;
    char *line = NULL;   //getline makes this as big as we need
    size_t size = 0;

    if (argc > 2) {
        print_error("An error has occurred: too many files\n");
        exit(1);
    }

    //batch mode reads the commands from a file
    if (argc == 2) {
        input = fopen(argv[1], "r");
        if (input == NULL) {
            print_error("An error has occurred: cannot open batch file\n");
            exit(1);
        }
    }

    while (1) {
        //the prompt is only print in interactive mode
        if (argc == 1) {
            printf("wish> ");
            fflush(stdout);   //shows the prompt immediately
        }

        //this stops when the input ends
        if (getline(&line, &size, input) == -1) {
            exit(0);
        }

        //this splits the line at every & and saves the commands
        char *commands[100];
        int count = 0;
        char *command = strtok(line, "&");
        while (command != NULL) {
            if (count == 100) {
                print_error("An error has occurred: too many commands\n");
                break;
            }
            commands[count] = command;
            count++;
            command = strtok(NULL, "&");
        }

        //this starts all the commands
        for (int i = 0; i < count; i++) {
            run_command(commands[i]);
        }

        //this waits for all of them
        //wait returns -1 when there are no left
        while (wait(NULL) != -1) {
        }
    }
}