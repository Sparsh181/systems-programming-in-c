#include "shell.h"

char **tokenize_input(char *line, int *count) {
    char **tokens = malloc(256 * sizeof(char *));
    char *tok = strtok(line, " \t\r\n");
    int i = 0;
    
    while (tok != NULL && i < 255) {
        tokens[i++] = strdup(tok);
        tok = strtok(NULL, " \t\r\n");
    }
    tokens[i] = NULL;
    *count = i;
    return tokens;
}

// Enhanced syntax validation based on the grammar
int validate_syntax(char **tokens, int count) {
    if (count == 0) return 0;
    
    // Check for invalid starting tokens
    if (strcmp(tokens[0], ";") == 0 || strcmp(tokens[0], "&") == 0 || 
        strcmp(tokens[0], "|") == 0 || strcmp(tokens[0], ">") == 0 || 
        strcmp(tokens[0], ">>") == 0 || strcmp(tokens[0], "<") == 0) {
        return 0;
    }
    
    // Validate token sequence according to grammar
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
                return 0; // Consecutive operators not allowed
            }
        }
        
        // Check redirection operators have following arguments
        if (strcmp(tokens[i], ">") == 0 || strcmp(tokens[i], ">>") == 0 || 
            strcmp(tokens[i], "<") == 0) {
            if (i == count - 1 || strcmp(tokens[i+1], "|") == 0 || 
                strcmp(tokens[i+1], "&") == 0 || strcmp(tokens[i+1], ";") == 0) {
                return 0; // Redirection without filename
            }
        }
        
        // Check pipe operators have commands on both sides
        if (strcmp(tokens[i], "|") == 0) {
            if (i == 0 || i == count - 1) {
                return 0; // Pipe at beginning or end
            }
        }
    }
    
    // Check final token - only & is allowed as final operator
    if (count > 0) {
        char *last = tokens[count - 1];
        if (strcmp(last, ";") == 0 || strcmp(last, "|") == 0 || 
            strcmp(last, ">") == 0 || strcmp(last, ">>") == 0 || 
            strcmp(last, "<") == 0) {
            return 0;
        }
    }
    
    return 1;
}

// Parse command group (atomic commands separated by pipes)
// int parse_cmd_group(char **tokens, int start, int end, int background) {
//     // Count pipes in this group
//     int pipe_count = 0;
//     for (int i = start; i < end; i++) {
//         if (strcmp(tokens[i], "|") == 0) {
//             pipe_count++;
//         }
//     }
    
//     if (pipe_count > 0) {
//         // Handle pipeline
//         char ***commands = malloc((pipe_count + 1) * sizeof(char **));
//         int cmd_idx = 0;
//         int token_start = start;
        
//         for (int i = start; i <= end; i++) {
//             if (i == end || strcmp(tokens[i], "|") == 0) {
//                 int cmd_len = i - token_start;
//                 commands[cmd_idx] = malloc((cmd_len + 1) * sizeof(char *));
//                 for (int j = 0; j < cmd_len; j++) {
//                     commands[cmd_idx][j] = tokens[token_start + j];
//                 }
//                 commands[cmd_idx][cmd_len] = NULL;
//                 cmd_idx++;
//                 token_start = i + 1;
//             }
//         }
        
//         if (background) {
//             // For background pipeline
//             background_execution(tokens + start, end - start);
//         } else {
//             execute_pipeline(commands, pipe_count + 1);
//         }
        
//         // Cleanup
//         for (int i = 0; i < pipe_count + 1; i++) {
//             free(commands[i]);
//         }
//         free(commands);
//     } else {
//         // Simple atomic command (may include redirections)
//         if (background) {
//             background_execution(tokens + start, end - start);
//         } else {
//             execute_simple_command(tokens + start, end - start);
//         }
//     }
    
//     return 1;
// }


// Parse tokens and find command groups separated by ; and &
int parse_and_execute(char **tokens, int count) {
    if (count == 0) return 0;
    
    // Handle built-ins first
    if (strcmp(tokens[0], "exit") == 0) {
        exit(0);
    } else if (strcmp(tokens[0], "hop") == 0) {
        builtin_hop(tokens, count);
        return 1;
    } else if (strcmp(tokens[0], "reveal") == 0) {
        builtin_reveal(tokens, count);
        return 1;
    } else if (strcmp(tokens[0], "log") == 0) {
        builtin_log(tokens, count);
        return 1;
    } else if (strcmp(tokens[0], "activities") == 0) {
        builtin_activities();
        return 1;
    } else if (strcmp(tokens[0], "ping") == 0) {
        builtin_ping(tokens, count);
        return 1;
    } else if (strcmp(tokens[0], "fg") == 0) {
        builtin_fg(tokens, count);
        return 1;
    } else if (strcmp(tokens[0], "bg") == 0) {
        builtin_bg(tokens, count);
        return 1;
    }
    
    // Parse for sequential execution (;) and background (&)
    int start = 0;
    int background = 0;
    
    // Check if ends with &
    if (count > 0 && strcmp(tokens[count-1], "&") == 0) {
        background = 1;
        count--; // Remove & from processing
    }
    
    // For now, execute only the first command group (before ; or &)
    int end = count;
    for (int i = 0; i < count; i++) {
        if (strcmp(tokens[i], ";") == 0) {
            end = i;
            break;
        }
    }
    
    // Check for pipes in current command group
    int pipe_count = 0;
    for (int i = start; i < end; i++) {
        if (strcmp(tokens[i], "|") == 0) {
            pipe_count++;
        }
    }
    
    if (pipe_count > 0) {
        // Handle pipeline
        char ***commands = malloc((pipe_count + 1) * sizeof(char **));
        int cmd_idx = 0;
        int token_start = start;
        
        for (int i = start; i <= end; i++) {
            if (i == end || strcmp(tokens[i], "|") == 0) {
                int cmd_len = i - token_start;
                commands[cmd_idx] = malloc((cmd_len + 1) * sizeof(char *));
                for (int j = 0; j < cmd_len; j++) {
                    commands[cmd_idx][j] = tokens[token_start + j];
                }
                commands[cmd_idx][cmd_len] = NULL;
                cmd_idx++;
                token_start = i + 1;
            }
        }
        
        if (background) {
            // For background pipeline, we'll treat it as a simple command for now
            background_execution(tokens + start, end - start);
        } else {
            execute_pipeline(commands, pipe_count + 1);
        }
        
        // Cleanup
        for (int i = 0; i < pipe_count + 1; i++) {
            free(commands[i]);
        }
        free(commands);
    } else {
        // Simple command or command with redirection
        if (background) {
            background_execution(tokens + start, end - start);
        } else {
            execute_simple_command(tokens + start, end - start);
        }
    }
    
    return 1;
}

// Parse tokens according to grammar: shell_cmd -> cmd_group ((& | ;) cmd_group)* &?
// int parse_and_execute(char **tokens, int count) {
//     if (count == 0) return 0;
    
//     // Validate syntax first
//     if (!validate_syntax(tokens, count)) {
//         printf("Syntax error\n");
//         return 0;
//     }
    
//     // Handle built-ins first (these are atomic commands)
//     if (strcmp(tokens[0], "exit") == 0) {
//         exit(0);
//     } else if (strcmp(tokens[0], "hop") == 0) {
//         builtin_hop(tokens, count);
//         return 1;
//     } else if (strcmp(tokens[0], "reveal") == 0) {
//         builtin_reveal(tokens, count);
//         return 1;
//     } else if (strcmp(tokens[0], "log") == 0) {
//         builtin_log(tokens, count);
//         return 1;
//     } else if (strcmp(tokens[0], "activities") == 0) {
//         builtin_activities();
//         return 1;
//     } else if (strcmp(tokens[0], "ping") == 0) {
//         builtin_ping(tokens, count);
//         return 1;
//     } else if (strcmp(tokens[0], "fg") == 0) {
//         builtin_fg(tokens, count);
//         return 1;
//     } else if (strcmp(tokens[0], "bg") == 0) {
//         builtin_bg(tokens, count);
//         return 1;
//     }
    
//     // Parse shell command according to grammar
//     int i = 0;
//     while (i < count) {
//         // Find the end of current command group
//         int group_start = i;
//         int group_end = count;
//         int next_separator = -1;
//         int background_current = 0;
        
//         // Look for next separator (& or ;)
//         for (int j = i; j < count; j++) {
//             if (strcmp(tokens[j], "&") == 0 || strcmp(tokens[j], ";") == 0) {
//                 group_end = j;
//                 next_separator = j;
//                 break;
//             }
//         }
        
//         // Check if this group should run in background
//         // Background if: ends with & OR (is last group AND original command ended with &)
//         if (next_separator != -1 && strcmp(tokens[next_separator], "&") == 0) {
//             background_current = 1;
//         } else if (group_end == count && count > 0 && strcmp(tokens[count-1], "&") == 0) {
//             background_current = 1;
//             group_end--; // Don't include the & in the command
//         }
        
//         // Execute current command group
//         if (group_end > group_start) {
//             parse_cmd_group(tokens, group_start, group_end, background_current);
//         }
        
//         // Move to next command group
//         if (next_separator != -1) {
//             i = next_separator + 1;
//         } else {
//             break;
//         }
//     }
    
//     return 1;
// }