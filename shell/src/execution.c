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
        perror("output redirection");
        exit(1);
    }
    dup2(fd, STDOUT_FILENO);
    close(fd);
}

int setup_redirections(parsed_command_t *cmd) {
    if (cmd->input_file) {
        int fd = open(cmd->input_file, O_RDONLY);
        if (fd < 0) {
            if (errno == ENOENT) {
                fprintf(stderr, "No such file or directory\n");
            } else {
                perror("input redirection");
            }
            return -1;
        }
        dup2(fd, STDIN_FILENO);
        close(fd);
    }
    
    if (cmd->output_file) {
        int flags = O_WRONLY | O_CREAT;
        flags |= cmd->append_output ? O_APPEND : O_TRUNC;
        int fd = open(cmd->output_file, flags, 0644);
        if (fd < 0) {
            if (errno == EACCES || errno == EROFS || errno == EISDIR) {
                fprintf(stderr, "Unable to create file for writing\n");
            } else {
                perror("output redirection");
            }
            return -1;
        }
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }
    
    return 0;
}


// New implementation for pipelines with proper redirection support
void execute_pipeline_new(parsed_command_t *commands, int n) {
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
            
            // Set up pipes BEFORE redirections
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
            
            // Set up redirections (this may override pipe setup for first/last commands)
            if (setup_redirections(&commands[i]) < 0) {
                exit(1);
            }
            
            // Check if it's a builtin - if so, execute it in the child process
            if (is_builtin(commands[i].args[0])) {
                int count = 0;
                while (commands[i].args[count]) count++;
                
                if (strcmp(commands[i].args[0], "hop") == 0) {
                    builtin_hop(commands[i].args, count);
                } else if (strcmp(commands[i].args[0], "reveal") == 0) {
                    builtin_reveal(commands[i].args, count);
                } else if (strcmp(commands[i].args[0], "log") == 0) {
                    builtin_log(commands[i].args, count);
                } else if (strcmp(commands[i].args[0], "activities") == 0) {
                    builtin_activities();
                } else if (strcmp(commands[i].args[0], "ping") == 0) {
                    builtin_ping(commands[i].args, count);
                } else if (strcmp(commands[i].args[0], "fg") == 0) {
                    builtin_fg(commands[i].args, count);
                } else if (strcmp(commands[i].args[0], "bg") == 0) {
                    builtin_bg(commands[i].args, count);
                }
                exit(0);
            }
            
            execvp(commands[i].args[0], commands[i].args);
            
            // Handle command not found
            if (errno == ENOENT) {
                fprintf(stderr, "Command not found!\n");
                exit(127);
            } else {
                perror("execvp");
                exit(1);
            }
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

void execute_pipeline_background_new(parsed_command_t *commands, int n) {
    if (n == 0) return;
    
    // Create command string for job tracking
    char cmd_str[256] = {0};
    for (int i = 0; i < n; i++) {
        strncat(cmd_str, commands[i].args[0], sizeof(cmd_str) - strlen(cmd_str) - 1);
        if (i < n - 1) {
            strncat(cmd_str, " | ", sizeof(cmd_str) - strlen(cmd_str) - 1);
        }
    }
    
    int pipefd[2 * (n - 1)];
    pid_t pids[n];
    
    // Create all pipes
    for (int i = 0; i < n - 1; i++) {
        if (pipe(pipefd + i * 2) < 0) {
            perror("pipe");
            return;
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
            
            // For background processes, redirect stdin from /dev/null (only for first command)
            if (i == 0 && !commands[i].input_file) {
                int dev_null = open("/dev/null", O_RDONLY);
                if (dev_null >= 0) {
                    dup2(dev_null, STDIN_FILENO);
                    close(dev_null);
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
            
            // Set up redirections (may override pipe/dev/null setup)
            if (setup_redirections(&commands[i]) < 0) {
                exit(1);
            }
            
            // Check if it's a builtin
            if (is_builtin(commands[i].args[0])) {
                int count = 0;
                while (commands[i].args[count]) count++;
                
                if (strcmp(commands[i].args[0], "hop") == 0) {
                    builtin_hop(commands[i].args, count);
                } else if (strcmp(commands[i].args[0], "reveal") == 0) {
                    builtin_reveal(commands[i].args, count);
                } else if (strcmp(commands[i].args[0], "log") == 0) {
                    builtin_log(commands[i].args, count);
                } else if (strcmp(commands[i].args[0], "activities") == 0) {
                    builtin_activities();
                } else if (strcmp(commands[i].args[0], "ping") == 0) {
                    builtin_ping(commands[i].args, count);
                } else if (strcmp(commands[i].args[0], "fg") == 0) {
                    builtin_fg(commands[i].args, count);
                } else if (strcmp(commands[i].args[0], "bg") == 0) {
                    builtin_bg(commands[i].args, count);
                }
                exit(0);
            }
            
            execvp(commands[i].args[0], commands[i].args);
            
            // Handle command not found
            if (errno == ENOENT) {
                fprintf(stderr, "Command not found!\n");
                exit(127);
            } else {
                perror("execvp");
                exit(1);
            }
        } else if (pid > 0) {
            pids[i] = pid;
        } else {
            perror("fork");
            return;
        }
    }
    
    // Close all pipe fds in parent
    for (int j = 0; j < 2 * (n - 1); j++) {
        close(pipefd[j]);
    }
    
    // Add job tracking for the pipeline (use first process as representative)
    int job_id = job_count + 1;
    add_job(pids[0], cmd_str, "Running");
    printf("[%d] %d\n", job_id, pids[0]);
}

void execute_simple_foreground_new(parsed_command_t *cmd) {
    pid_t pid = fork();
    if (pid == 0) {
        // Child process
        if (setpgid(0, 0) == -1) {
            perror("setpgid");
        }
        
        // Set up redirections
        if (setup_redirections(cmd) < 0) {
            exit(1);
        }
        
        execvp(cmd->args[0], cmd->args);
        
        // Q117: Specific error handling for command not found
        if (errno == ENOENT) {
            fprintf(stderr, "Command not found!\n");
            exit(127);
        } else {
            perror("execvp");
            exit(1);
        }
    } else if (pid > 0) {
        fg_pid = pid;
        // Give terminal control to child
        if (isatty(STDIN_FILENO)) {
            if (tcsetpgrp(STDIN_FILENO, pid) == -1) {
                if (errno != EPERM && errno != ENOTTY) {
                    perror("tcsetpgrp");
                }
            }
        }
        
        int status;
        waitpid(pid, &status, WUNTRACED);
        
        // Return terminal control to shell
        if (isatty(STDIN_FILENO)) {
            if (tcsetpgrp(STDIN_FILENO, getpgrp()) == -1) {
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

void execute_simple_background_new(parsed_command_t *cmd) {
    pid_t pid = fork();
    if (pid == 0) {
        // Child process
        if (setpgid(0, 0) == -1) {
            perror("setpgid");
        }
        
        // Redirect stdin from /dev/null if no input redirection specified
        if (!cmd->input_file) {
            int dev_null = open("/dev/null", O_RDONLY);
            if (dev_null >= 0) {
                dup2(dev_null, STDIN_FILENO);
                close(dev_null);
            }
        }
        
        // Set up redirections
        if (setup_redirections(cmd) < 0) {
            exit(1);
        }
        
        execvp(cmd->args[0], cmd->args);
        
        // Command not found handling
        if (errno == ENOENT) {
            fprintf(stderr, "Command not found!\n");
            exit(127);
        } else {
            perror("execvp");
            exit(1);
        }
    } else if (pid > 0) {
        // Create command string for job tracking
        char cmd_str[256] = {0};
        for (int i = 0; cmd->args[i] && i < 10; i++) {
            strncat(cmd_str, cmd->args[i], sizeof(cmd_str) - strlen(cmd_str) - 1);
            if (cmd->args[i + 1]) {
                strncat(cmd_str, " ", sizeof(cmd_str) - strlen(cmd_str) - 1);
            }
        }
        
        int job_id = job_count + 1;
        add_job(pid, cmd_str, "Running");
        // Print to stderr
        fprintf(stderr, "[%d] %d\n", job_id, pid);
    } else {
        perror("fork");
    }
}
// Keep original functions for backward compatibility with existing code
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
            
            // Handle command not found
            if (errno == ENOENT) {
                fprintf(stderr, "Command not found!\n");
                exit(127);
            } else {
                perror("execvp");
                exit(1);
            }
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
            
            // Handle command not found
            if (errno == ENOENT) {
                fprintf(stderr, "Command not found!\n");
                exit(127);
            } else {
                perror("execvp");
                exit(1);
            }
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

void execute_pipeline_background(char ***commands, int n) {
    if (n == 0) return;
    
    // Create command string for job tracking
    char cmd_str[256] = {0};
    for (int i = 0; i < n; i++) {
        strncat(cmd_str, commands[i][0], sizeof(cmd_str) - strlen(cmd_str) - 1);
        if (i < n - 1) {
            strncat(cmd_str, " | ", sizeof(cmd_str) - strlen(cmd_str) - 1);
        }
    }
    
    int pipefd[2 * (n - 1)];
    pid_t pids[n];
    
    // Create all pipes
    for (int i = 0; i < n - 1; i++) {
        if (pipe(pipefd + i * 2) < 0) {
            perror("pipe");
            return;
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
            
            // Redirect stdin from /dev/null for background processes
            if (i == 0) {
                int dev_null = open("/dev/null", O_RDONLY);
                if (dev_null >= 0) {
                    dup2(dev_null, STDIN_FILENO);
                    close(dev_null);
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
            
            // Handle command not found
            if (errno == ENOENT) {
                fprintf(stderr, "Command not found!\n");
                exit(127);
            } else {
                perror("execvp");
                exit(1);
            }
        } else if (pid > 0) {
            pids[i] = pid;
        } else {
            perror("fork");
            return;
        }
    }
    
    // Close all pipe fds in parent
    for (int j = 0; j < 2 * (n - 1); j++) {
        close(pipefd[j]);
    }
    
    // Add job tracking for the pipeline (use first process as representative)
    int job_id = job_count + 1;
    add_job(pids[0], cmd_str, "Running");
    printf("[%d] %d\n", job_id, pids[0]);
}

void execute_simple_command(char **tokens, int count) {
    if (count == 0) return;
    
    // Parse for redirection (same as before)
    char **cmd_args = malloc((count + 1) * sizeof(char *));
    int cmd_count = 0;
    char *input_file = NULL;
    char *output_file = NULL;
    int append_output = 0;
    
    for (int i = 0; i < count; i++) {
        if (strcmp(tokens[i], "<") == 0) {
            if (i + 1 < count) {
                input_file = tokens[i + 1];
                i++;
            }
        } else if (strcmp(tokens[i], ">") == 0) {
            if (i + 1 < count) {
                output_file = tokens[i + 1];
                append_output = 0;
                i++;
            }
        } else if (strcmp(tokens[i], ">>") == 0) {
            if (i + 1 < count) {
                output_file = tokens[i + 1];
                append_output = 1;
                i++;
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
        
        // Q117: Specific error handling for command not found
        if (errno == ENOENT) {
            fprintf(stderr, "Command not found!\n");
            exit(127);
        } else {
            perror("execvp");
            exit(1);
        }
    } else if (pid > 0) {
        // Parent process
        fg_pid = pid;
        
        if (isatty(STDIN_FILENO)) {
            if (tcsetpgrp(STDIN_FILENO, pid) == -1) {
                if (errno != EPERM && errno != ENOTTY) {
                    perror("tcsetpgrp");
                }
            }
        }
        
        int status;
        waitpid(pid, &status, WUNTRACED);
        
        if (isatty(STDIN_FILENO)) {
            if (tcsetpgrp(STDIN_FILENO, getpgrp()) == -1) {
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

void background_execution(char **tokens, int count) {
    // Same parsing as before...
    char **cmd_args = malloc((count + 1) * sizeof(char *));
    int cmd_count = 0;
    char *input_file = NULL;
    char *output_file = NULL;
    int append_output = 0;
    
    for (int i = 0; i < count; i++) {
        if (strcmp(tokens[i], "<") == 0) {
            if (i + 1 < count) {
                input_file = tokens[i + 1];
                i++;
            }
        } else if (strcmp(tokens[i], ">") == 0) {
            if (i + 1 < count) {
                output_file = tokens[i + 1];
                append_output = 0;
                i++;
            }
        } else if (strcmp(tokens[i], ">>") == 0) {
            if (i + 1 < count) {
                output_file = tokens[i + 1];
                append_output = 1;
                i++;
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
        if (setpgid(0, 0) == -1) {
            perror("setpgid");
        }
        
        // Handle redirections
        if (input_file) {
            handle_input_redirection(input_file);
        } else {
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
        
        // Q117: Command not found handling
        if (errno == ENOENT) {
            fprintf(stderr, "Command not found!\n");
        } else {
            fprintf(stderr, "%s with pid %d exited abnormally\n", cmd_args[0], getpid());
        }
        exit(1);
    } else if (pid > 0) {
        // Parent process
        int job_id = job_count + 1;
        add_job(pid, cmd_str, "Running");
        // Q68: Print to stderr
        fprintf(stderr, "[%d] %d\n", job_id, pid);
    } else {
        perror("fork");
    }
    
    free(cmd_args);
}