#include "shell.h"

char **tokenize_input(char *line, int *count) {
    // Q95: Preserve leading/trailing whitespace handling
    char **tokens = malloc(256 * sizeof(char *));
    if (!tokens) {
        perror("malloc");
        *count = 0;
        return NULL;
    }
    
    // Skip leading whitespace but don't modify original
    char *start = line;
    while (*start && (*start == ' ' || *start == '\t' || *start == '\r')) {
        start++;
    }
    
    int i = 0;
    char buf[SHELL_MAX_INPUT]; // Buffer for current token
    int buf_idx = 0;
    int in_quotes = 0;
    
    // Process each character
    for (char *p = start; *p; p++) {
        // Handle quotes (simple implementation - doesn't handle escaping)
        if (*p == '"') {
            in_quotes = !in_quotes;
            continue; // Skip the quote character itself
        }
        
        // If in quotes, add character to current token
        if (in_quotes) {
            buf[buf_idx++] = *p;
            continue;
        }
        
        // Special operators - treat as separate tokens
        if (*p == ';' || *p == '&' || *p == '|' || *p == '<') {
            // If we have a token in progress, finish it
            if (buf_idx > 0) {
                buf[buf_idx] = '\0';
                tokens[i] = strdup(buf);
                if (!tokens[i]) goto cleanup;
                i++;
                buf_idx = 0;
            }
            
            // Handle '>>' as a single token
            if (*p == '>' && *(p+1) == '>') {
                tokens[i] = strdup(">>");
                if (!tokens[i]) goto cleanup;
                i++;
                p++; // Skip the next '>'
            } else {
                // Create a token for the operator
                buf[0] = *p;
                buf[1] = '\0';
                tokens[i] = strdup(buf);
                if (!tokens[i]) goto cleanup;
                i++;
            }
            continue;
        }
        
        // Regular whitespace - end current token
        if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
            if (buf_idx > 0) {
                buf[buf_idx] = '\0';
                tokens[i] = strdup(buf);
                if (!tokens[i]) goto cleanup;
                i++;
                buf_idx = 0;
            }
            continue;
        }
        
        // Regular character - add to current token
        buf[buf_idx++] = *p;
    }
    
    // Handle any remaining token
    if (buf_idx > 0) {
        buf[buf_idx] = '\0';
        tokens[i] = strdup(buf);
        if (!tokens[i]) goto cleanup;
        i++;
    }
    
    tokens[i] = NULL;
    *count = i;
    return tokens;

cleanup:
    for (int j = 0; j < i; j++) {
        free(tokens[j]);
    }
    free(tokens);
    *count = 0;
    return NULL;
}

int validate_syntax(char **tokens, int count) {
    if (count == 0) return 1;
    
    // Check for invalid starting tokens
    if (strcmp(tokens[0], ";") == 0 || strcmp(tokens[0], "&") == 0 || 
        strcmp(tokens[0], "|") == 0 || strcmp(tokens[0], ">") == 0 || 
        strcmp(tokens[0], ">>") == 0 || strcmp(tokens[0], "<") == 0) {
        return 0;
    }
    
    // Check for invalid ending tokens (except &)
    if (count > 0) {
        char *last = tokens[count - 1];
        if (strcmp(last, ";") == 0 || strcmp(last, "|") == 0 || 
            strcmp(last, ">") == 0 || strcmp(last, ">>") == 0 || 
            strcmp(last, "<") == 0) {
            return 0;
        }
    }
    
    // Validate token sequence
    for (int i = 0; i < count; i++) {
        // Check for consecutive operators
        if (i < count - 1) {
            int is_current_operator = (strcmp(tokens[i], "|") == 0 || 
                                     strcmp(tokens[i], "&") == 0 || 
                                     strcmp(tokens[i], ";") == 0 ||
                                     strcmp(tokens[i], ">") == 0 ||
                                     strcmp(tokens[i], ">>") == 0 ||
                                     strcmp(tokens[i], "<") == 0);
            int is_next_operator = (strcmp(tokens[i+1], "|") == 0 || 
                                  strcmp(tokens[i+1], "&") == 0 || 
                                  strcmp(tokens[i+1], ";") == 0 ||
                                  strcmp(tokens[i+1], ">") == 0 ||
                                  strcmp(tokens[i+1], ">>") == 0 ||
                                  strcmp(tokens[i+1], "<") == 0);
            
            if (is_current_operator && is_next_operator) {
                return 0;
            }
        }
        
        // Check redirection operators have following arguments
        if (strcmp(tokens[i], ">") == 0 || strcmp(tokens[i], ">>") == 0 || 
            strcmp(tokens[i], "<") == 0) {
            if (i == count - 1 || strcmp(tokens[i+1], "|") == 0 || 
                strcmp(tokens[i+1], "&") == 0 || strcmp(tokens[i+1], ";") == 0) {
                return 0;
            }
        }
        
        // Check pipe operators have commands on both sides
        if (strcmp(tokens[i], "|") == 0) {
            if (i == 0 || i == count - 1) {
                return 0;
            }
        }
    }
    
    // Special check for & followed by ;
    for (int i = 0; i < count - 1; i++) {
        if (strcmp(tokens[i], "&") == 0 && strcmp(tokens[i+1], ";") == 0) {
            return 0;
        }
    }
    
    return 1;
}

// Parse a single command and extract redirections
parsed_command_t parse_command_with_redirections(char **tokens, int start, int end) {
    parsed_command_t cmd = {0};
    
    // Count non-redirection tokens
    int arg_count = 0;
    for (int i = start; i < end; i++) {
        if (strcmp(tokens[i], ">") != 0 && strcmp(tokens[i], ">>") != 0 && 
            strcmp(tokens[i], "<") != 0) {
            // Check if this token follows a redirection operator
            int is_redirect_target = 0;
            if (i > start) {
                if (strcmp(tokens[i-1], ">") == 0 || strcmp(tokens[i-1], ">>") == 0 || 
                    strcmp(tokens[i-1], "<") == 0) {
                    is_redirect_target = 1;
                }
            }
            if (!is_redirect_target) {
                arg_count++;
            }
        }
    }
    
    // Allocate args array
    cmd.args = malloc((arg_count + 1) * sizeof(char *));
    int arg_idx = 0;
    
    // Parse tokens - handle multiple redirections by using the last one
    for (int i = start; i < end; i++) {
        if (strcmp(tokens[i], "<") == 0) {
            if (i + 1 < end) {
                cmd.input_file = tokens[i + 1];  // Last input redirection wins
                i++; // Skip the filename
            }
        } else if (strcmp(tokens[i], ">") == 0) {
            if (i + 1 < end) {
                cmd.output_file = tokens[i + 1];  // Last output redirection wins
                cmd.append_output = 0;
                i++; // Skip the filename
            }
        } else if (strcmp(tokens[i], ">>") == 0) {
            if (i + 1 < end) {
                cmd.output_file = tokens[i + 1];  // Last output redirection wins
                cmd.append_output = 1;
                i++; // Skip the filename
            }
        } else {
            // Regular argument
            cmd.args[arg_idx++] = tokens[i];
        }
    }
    cmd.args[arg_idx] = NULL;
    
    return cmd;
}

// Check if a command is a builtin
int is_builtin(char *cmd) {
    return (strcmp(cmd, "hop") == 0 || strcmp(cmd, "reveal") == 0 || 
            strcmp(cmd, "log") == 0 || strcmp(cmd, "activities") == 0 ||
            strcmp(cmd, "ping") == 0 || strcmp(cmd, "fg") == 0 || 
            strcmp(cmd, "bg") == 0 || strcmp(cmd, "exit") == 0);
}

// Execute builtin command with redirection support
int execute_builtin_with_redirections(parsed_command_t *cmd) {
    int saved_stdout = -1, saved_stdin = -1;
    int output_fd = -1, input_fd = -1;
    
    // Handle output redirection
    if (cmd->output_file) {
        saved_stdout = dup(STDOUT_FILENO);
        int flags = O_WRONLY | O_CREAT;
        flags |= cmd->append_output ? O_APPEND : O_TRUNC;
        output_fd = open(cmd->output_file, flags, 0644);
        if (output_fd < 0) {
            if (errno == EACCES || errno == EROFS || errno == EISDIR) {
                fprintf(stderr, "Unable to create file for writing\n");
            } else {
                perror("output redirection");
            }
            return -1;
        }
        dup2(output_fd, STDOUT_FILENO);
    }
    
    // Handle input redirection
    if (cmd->input_file) {
        saved_stdin = dup(STDIN_FILENO);
        input_fd = open(cmd->input_file, O_RDONLY);
        if (input_fd < 0) {
            if (errno == ENOENT) {
                fprintf(stderr, "No such file or directory\n");
            } else {
                perror("input redirection");
            }
            if (saved_stdout >= 0) {
                dup2(saved_stdout, STDOUT_FILENO);
                close(saved_stdout);
            }
            if (output_fd >= 0) close(output_fd);
            return -1;
        }
        dup2(input_fd, STDIN_FILENO);
    }
    
    // Execute builtin
    int result = 0;
    int count = 0;
    while (cmd->args[count]) count++; // Count arguments
    
    if (strcmp(cmd->args[0], "hop") == 0) {
        builtin_hop(cmd->args, count);
    } else if (strcmp(cmd->args[0], "reveal") == 0) {
        builtin_reveal(cmd->args, count);
    } else if (strcmp(cmd->args[0], "log") == 0) {
        builtin_log(cmd->args, count);
    } else if (strcmp(cmd->args[0], "activities") == 0) {
        builtin_activities();
    } else if (strcmp(cmd->args[0], "ping") == 0) {
        builtin_ping(cmd->args, count);
    } else if (strcmp(cmd->args[0], "fg") == 0) {
        builtin_fg(cmd->args, count);
    } else if (strcmp(cmd->args[0], "bg") == 0) {
        builtin_bg(cmd->args, count);
    } else if (strcmp(cmd->args[0], "exit") == 0) {
        exit(0);
    }
    
    // Restore file descriptors
    if (saved_stdout >= 0) {
        dup2(saved_stdout, STDOUT_FILENO);
        close(saved_stdout);
    }
    if (saved_stdin >= 0) {
        dup2(saved_stdin, STDIN_FILENO);
        close(saved_stdin);
    }
    if (output_fd >= 0) close(output_fd);
    if (input_fd >= 0) close(input_fd);
    
    return result;
}

// Fixed parse_and_execute function
int parse_and_execute(char **tokens, int count) {
    if (count == 0) return 0;
    
    // Parse shell command according to grammar: shell_cmd -> cmd_group ((& | ;) cmd_group)* &?
    int i = 0;
    while (i < count) {
        // Find the end of current command group
        int group_start = i;
        int group_end = count;
        int next_separator = -1;
        int background_current = 0;
        
        // Look for next separator (& or ;) - find the FIRST one
        for (int j = i; j < count; j++) {
            if (strcmp(tokens[j], "&") == 0 || strcmp(tokens[j], ";") == 0) {
                group_end = j;
                next_separator = j;
                break;
            }
        }
        
        // Check if this group should run in background
        if (next_separator != -1 && strcmp(tokens[next_separator], "&") == 0) {
            background_current = 1;
        } else if (group_end == count && count > 0 && strcmp(tokens[count-1], "&") == 0) {
            // Handle trailing & case
            background_current = 1;
            group_end--; // Don't include the & in the command
        }
        
        // Execute current command group
        if (group_end > group_start) {
            execute_cmd_group(tokens, group_start, group_end, background_current);
        }
        
        // Move to next command group
        if (next_separator != -1) {
            i = next_separator + 1;
        } else {
            break;
        }
    }
    
    return 1;
}

// Execute a command group (may contain pipes)
void execute_cmd_group(char **tokens, int start, int end, int background) {
    // Count pipes in this group
    int pipe_count = 0;
    for (int i = start; i < end; i++) {
        if (strcmp(tokens[i], "|") == 0) {
            pipe_count++;
        }
    }
    
    if (pipe_count > 0) {
        // Handle pipeline
        parsed_command_t *commands = malloc((pipe_count + 1) * sizeof(parsed_command_t));
        int cmd_idx = 0;
        int token_start = start;
        
        // Parse each command in the pipeline
        for (int i = start; i <= end; i++) {
            if (i == end || strcmp(tokens[i], "|") == 0) {
                commands[cmd_idx] = parse_command_with_redirections(tokens, token_start, i);
                cmd_idx++;
                token_start = i + 1;
            }
        }
        
        if (background) {
            execute_pipeline_background_new(commands, pipe_count + 1);
        } else {
            execute_pipeline_new(commands, pipe_count + 1);
        }
        
        // Cleanup
        for (int i = 0; i < pipe_count + 1; i++) {
            free(commands[i].args);
        }
        free(commands);
    } else {
        // Simple command with possible redirections
        parsed_command_t cmd = parse_command_with_redirections(tokens, start, end);
        
        // Check if it's a builtin command
        if (cmd.args[0] && is_builtin(cmd.args[0])) {
            if (background) {
                // For background builtins, we need to fork
                pid_t pid = fork();
                if (pid == 0) {
                    // Child process
                    if (setpgid(0, 0) == -1) {
                        perror("setpgid");
                    }
                    
                    // Redirect stdin from /dev/null if no input redirection specified
                    if (!cmd.input_file) {
                        int dev_null = open("/dev/null", O_RDONLY);
                        if (dev_null >= 0) {
                            dup2(dev_null, STDIN_FILENO);
                            close(dev_null);
                        }
                    }
                    
                    execute_builtin_with_redirections(&cmd);
                    exit(0);
                } else if (pid > 0) {
                    // Create command string for job tracking
                    char cmd_str[256] = {0};
                    for (int i = 0; cmd.args[i] && i < 10; i++) {
                        strncat(cmd_str, cmd.args[i], sizeof(cmd_str) - strlen(cmd_str) - 1);
                        if (cmd.args[i + 1]) {
                            strncat(cmd_str, " ", sizeof(cmd_str) - strlen(cmd_str) - 1);
                        }
                    }
                    
                    int job_id = job_count + 1;
                    add_job(pid, cmd_str, "Running");
                    fprintf(stderr, "[%d] %d\n", job_id, pid);
                } else {
                    perror("fork");
                }
            } else {
                // Foreground builtin
                execute_builtin_with_redirections(&cmd);
            }
        } else {
            // External command
            if (background) {
                execute_simple_background_new(&cmd);
            } else {
                execute_simple_foreground_new(&cmd);
            }
        }
        
        free(cmd.args);
    }
}