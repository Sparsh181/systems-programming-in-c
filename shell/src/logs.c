#include "shell.h"

void add_to_log(const char *command) {
    // Don't add if identical to previous command
    if (log_count > 0) {
        int prev_idx = (log_start + log_count - 1) % MAX_LOG_SIZE;
        if (strcmp(log_history[prev_idx], command) == 0) {
            return;
        }
    }
    
    if (log_count < MAX_LOG_SIZE) {
        // Still have space
        strcpy(log_history[log_count], command);
        log_count++;
    } else {
        // Buffer is full, overwrite oldest
        strcpy(log_history[log_start], command);
        log_start = (log_start + 1) % MAX_LOG_SIZE;
    }
}

void print_log(void) {
    for (int i = 0; i < log_count; i++) {
        int idx = (log_start + i) % MAX_LOG_SIZE;
        printf("%s\n", log_history[idx]);
    }
}

void clear_log(void) {
    log_count = 0;
    log_start = 0;
}

void execute_from_log(int index) {
    if (index < 1 || index > log_count) {
        return; // Invalid index
    }
    
    // Index is 1-based, newest to oldest
    int actual_idx = (log_start + log_count - index) % MAX_LOG_SIZE;
    char *command = log_history[actual_idx];
    
    printf("%s\n", command);
    
    // Parse and execute the command
    char *line = strdup(command);
    int count;
    char **tokens = tokenize_input(line, &count);
    
    if (count > 0 && validate_syntax(tokens, count)) {
        parse_and_execute(tokens, count);
    }
    
    // Cleanup
    for (int i = 0; i < count; i++) free(tokens[i]);
    free(tokens);
    free(line);
}