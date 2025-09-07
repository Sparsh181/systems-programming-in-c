#include "shell.h"

// Global variable definitions
char HOME[PATH_MAX];
char PREV[PATH_MAX];
Job jobs[MAX_JOBS];
int job_count = 0;
pid_t fg_pid = -1;
char log_history[MAX_LOG_SIZE][SHELL_MAX_INPUT];
int log_count = 0;
int log_start = 0;

int main() {
    init_prompt();
    setup_signal_handlers();
    
    char line[SHELL_MAX_INPUT];
    
    while (1) {
        // Check for completed background jobs
        update_jobs();
        
        print_prompt();
        
        if (!fgets(line, sizeof(line), stdin)) {
            handle_eof();
        }
        
        // Remove newline if present
        line[strcspn(line, "\n")] = 0;
        
        // Skip empty input
        if (strlen(line) == 0) continue;
        
        int count;
        char **tokens = tokenize_input(line, &count);
        if (count == 0) {
            free(tokens);
            continue;
        }
        
        // Validate syntax
        if (!validate_syntax(tokens, count)) {
            printf("Invalid Syntax!\n");
            for (int i = 0; i < count; i++) free(tokens[i]);
            free(tokens);
            continue;
        }
        
        // Add to log if not a log command
        int is_log_cmd = 0;
        for (int i = 0; i < count; i++) {
            if (strcmp(tokens[i], "log") == 0) {
                is_log_cmd = 1;
                break;
            }
        }
        if (!is_log_cmd) {
            add_to_log(line);
        }
        
        // Parse and execute
        parse_and_execute(tokens, count);
        
        // Cleanup
        for (int i = 0; i < count; i++) free(tokens[i]);
        free(tokens);
    }
    
    return 0;
}