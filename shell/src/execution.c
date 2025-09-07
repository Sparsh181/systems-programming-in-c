#include "shell.h"

void handle_input_redirection(char *filename) {
    int fd = open(filename, O_RDONLY);
    if (fd < 0) {
        perror("No such file or directory");
        exit(1);
    }
    dup2(fd, STDIN_FILENO);
    close(fd);
}

void handle_output_redirection(char *filename, int append) {
    int fd;
    if (append) {
        fd = open(filename, O_WRONLY | O_CREAT | O_APPEND, 0644);
    } else {
        fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    }
    if (fd < 0) {
        perror("open");
        exit(1);
    }
    dup2(fd, STDOUT_FILENO);
    close(fd);
}

void execute_simple_command(char **tokens, int count) {
    if (count == 0) return;
    
    // Parse for redirection
    char **cmd_args = malloc((count + 1) * sizeof(char *));
    int cmd_count = 0;
    char *input_file = NULL;
    char *output_file = NULL;
    int append_output = 0;
    
    for (int i = 0; i < count; i++) {
        if (strcmp(tokens[i], "<") == 0) {
            if (i + 1 < count) {
                input_file = tokens[i + 1];
                i++; // Skip the filename
            }
        } else if (strcmp(tokens[i], ">") == 0) {
            if (i + 1 < count) {
                output_file = tokens[i + 1];
                append_output = 0;
                i++; // Skip the filename
            }
        } else if (strcmp(tokens[i], ">>") == 0) {
            if (i + 1 < count) {
                output_file = tokens[i + 1];
                append_output = 1;
                i++; // Skip the filename
            }
        } else {
            cmd_args[cmd_count++] = tokens[i];
        }
    }
    cmd_args[cmd_count] = NULL;
    
    if (cmd_count == 0) {
        free(cmd_args);
        return;
    }
    
    pid_t pid = fork();
    if (pid == 0) {
        // Child process
        
        // Set up process group
        if (setpgid(0, 0) == -1) {
            perror("setpgid");
        }
        
        // Handle redirections
        if (input_file) {
            handle_input_redirection(input_file);
        }
        if (output_file) {
            handle_output_redirection(output_file, append_output);
        }
        
        execvp(cmd_args[0], cmd_args);
        perror("execvp");
        exit(1);
    } else if (pid > 0) {
        // Parent process
        fg_pid = pid;
        
        // Give terminal control to child only if we have terminal control
        if (isatty(STDIN_FILENO)) {
            if (tcsetpgrp(STDIN_FILENO, pid) == -1) {
                // Only print error if it's not expected
                if (errno != EPERM && errno != ENOTTY) {
                    perror("tcsetpgrp");
                }
            }
        }
        
        int status;
        waitpid(pid, &status, WUNTRACED);
        
        // Return terminal control to shell only if we have terminal control
        if (isatty(STDIN_FILENO)) {
            if (tcsetpgrp(STDIN_FILENO, getpgrp()) == -1) {
                // Only print error if it's not expected
                if (errno != EPERM && errno != ENOTTY) {
                    perror("tcsetpgrp");
                }
            }
        }
        
        fg_pid = -1;
    } else {
        perror("fork");
    }
    
    free(cmd_args);
}

void execute_pipeline(char ***commands, int n) {
    if (n == 0) return;
    
    int pipefd[2 * (n - 1)];
    pid_t pids[n];
    
    // Create all pipes
    for (int i = 0; i < n - 1; i++) {
        if (pipe(pipefd + i * 2) < 0) {
            perror("pipe");
            exit(1);
        }
    }
    
    // Fork processes for each command
    for (int i = 0; i < n; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            // Child process
            
            // Set up process group (first process becomes group leader)
            if (i == 0) {
                if (setpgid(0, 0) == -1) {
                    perror("setpgid");
                }
            } else {
                if (setpgid(0, pids[0]) == -1) {
                    perror("setpgid");
                }
            }
            
            // Set up pipes
            if (i > 0) {
                // Not first command, read from previous pipe
                dup2(pipefd[(i - 1) * 2], STDIN_FILENO);
            }
            if (i < n - 1) {
                // Not last command, write to next pipe
                dup2(pipefd[i * 2 + 1], STDOUT_FILENO);
            }
            
            // Close all pipe fds
            for (int j = 0; j < 2 * (n - 1); j++) {
                close(pipefd[j]);
            }
            
            execvp(commands[i][0], commands[i]);
            perror("execvp");
            exit(1);
        } else if (pid > 0) {
            pids[i] = pid;
            
            // Set process group for first process
            if (i == 0) {
                fg_pid = pid;
                // Give terminal control to child only if we have terminal control
                if (isatty(STDIN_FILENO)) {
                    if (tcsetpgrp(STDIN_FILENO, pid) == -1) {
                        // Only print error if it's not expected
                        if (errno != EPERM && errno != ENOTTY) {
                            perror("tcsetpgrp");
                        }
                    }
                }
            }
        } else {
            perror("fork");
            return;
        }
    }
    
    // Close all pipe fds in parent
    for (int j = 0; j < 2 * (n - 1); j++) {
        close(pipefd[j]);
    }
    
    // Wait for all processes
    for (int i = 0; i < n; i++) {
        int status;
        waitpid(pids[i], &status, 0);
    }
    
    // Return terminal control to shell only if we have terminal control
    if (isatty(STDIN_FILENO)) {
        if (tcsetpgrp(STDIN_FILENO, getpgrp()) == -1) {
            // Only print error if it's not expected
            if (errno != EPERM && errno != ENOTTY) {
                perror("tcsetpgrp");
            }
        }
    }
    
    fg_pid = -1;
}

void sequential_execution(char **commands, int count) {
    for (int i = 0; i < count; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            // Child process
            if (setpgid(0, 0) == -1) {
                perror("setpgid");
            }
            
            // Create a new array with just this command
            char *args[2];
            args[0] = commands[i];
            args[1] = NULL;
            
            execvp(commands[i], args);
            perror("execvp");
            exit(1);
        } else if (pid > 0) {
            // Parent process
            fg_pid = pid;
            
            // Give terminal control to child only if we have terminal control
            if (isatty(STDIN_FILENO)) {
                if (tcsetpgrp(STDIN_FILENO, pid) == -1) {
                    // Only print error if it's not expected
                    if (errno != EPERM && errno != ENOTTY) {
                        perror("tcsetpgrp");
                    }
                }
            }
            
            int status;
            waitpid(pid, &status, 0);
            
            // Return terminal control to shell only if we have terminal control
            if (isatty(STDIN_FILENO)) {
                if (tcsetpgrp(STDIN_FILENO, getpgrp()) == -1) {
                    // Only print error if it's not expected
                    if (errno != EPERM && errno != ENOTTY) {
                        perror("tcsetpgrp");
                    }
                }
            }
            
            fg_pid = -1;
        } else {
            perror("fork");
        }
    }
}

void background_execution(char **tokens, int count) {
    if (count == 0) return;
    
    // Parse for redirection in background commands too
    char **cmd_args = malloc((count + 1) * sizeof(char *));
    int cmd_count = 0;
    char *input_file = NULL;
    char *output_file = NULL;
    int append_output = 0;
    
    for (int i = 0; i < count; i++) {
        if (strcmp(tokens[i], "<") == 0) {
            if (i + 1 < count) {
                input_file = tokens[i + 1];
                i++; // Skip the filename
            }
        } else if (strcmp(tokens[i], ">") == 0) {
            if (i + 1 < count) {
                output_file = tokens[i + 1];
                append_output = 0;
                i++; // Skip the filename
            }
        } else if (strcmp(tokens[i], ">>") == 0) {
            if (i + 1 < count) {
                output_file = tokens[i + 1];
                append_output = 1;
                i++; // Skip the filename
            }
        } else {
            cmd_args[cmd_count++] = tokens[i];
        }
    }
    cmd_args[cmd_count] = NULL;
    
    if (cmd_count == 0) {
        free(cmd_args);
        return;
    }
    
    // Create command string for job tracking
    char cmd_str[256] = {0};
    for (int i = 0; i < cmd_count; i++) {
        strncat(cmd_str, cmd_args[i], sizeof(cmd_str) - strlen(cmd_str) - 1);
        if (i < cmd_count - 1) {
            strncat(cmd_str, " ", sizeof(cmd_str) - strlen(cmd_str) - 1);
        }
    }
    
    pid_t pid = fork();
    if (pid == 0) {
        // Child process
        
        // Set up new process group
        if (setpgid(0, 0) == -1) {
            perror("setpgid");
        }
        
        // Handle redirections
        if (input_file) {
            handle_input_redirection(input_file);
        } else {
            // Redirect stdin from /dev/null for background processes without input redirection
            int dev_null = open("/dev/null", O_RDONLY);
            if (dev_null >= 0) {
                dup2(dev_null, STDIN_FILENO);
                close(dev_null);
            }
        }
        
        if (output_file) {
            handle_output_redirection(output_file, append_output);
        }
        
        execvp(cmd_args[0], cmd_args);
        fprintf(stderr, "%s with pid %d exited abnormally\n", cmd_args[0], getpid());
        exit(1);
    } else if (pid > 0) {
        // Parent process
        int job_id = job_count + 1;
        add_job(pid, cmd_str, "Running");
        printf("[%d] %d\n", job_id, pid);
    } else {
        perror("fork");
    }
    
    free(cmd_args);
}