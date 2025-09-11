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
int hop_count = 0;
volatile sig_atomic_t signal_received = 0;

int main() {
    init_prompt();
    setup_signal_handlers();
    load_log_from_file(); // Q105/Q106: Load persistent log
    
    char line[SHELL_MAX_INPUT];
    
    while (1) {
        // Check for completed background jobs
        update_jobs();
        
        print_prompt();
        
        if (!fgets(line, sizeof(line), stdin)) {
            if (feof(stdin)) {
                handle_eof();
            }
            continue;
        }
        
        // Remove only the trailing newline, preserve other whitespace (Q95)
        size_t len = strlen(line);
        if (len > 0 && line[len-1] == '\n') {
            line[len-1] = '\0';
        }
        
        // Q52: Handle empty/whitespace-only input
        if (strlen(line) == 0 || strspn(line, " \t\r") == strlen(line)) {
            if (strlen(line) > 0) { // Only whitespace
                printf("Invalid Syntax!\n");
            }
            continue;
        }
        
        // Store original command for logging
        char original_line[SHELL_MAX_INPUT];
        strncpy(original_line, line, SHELL_MAX_INPUT - 1);
        original_line[SHELL_MAX_INPUT - 1] = '\0';
        
        int count;
        char **tokens = tokenize_input(line, &count);
        
        if (count == 0) {
            if (tokens) free(tokens);
            continue;
        }
        
        // Validate syntax
        if (!validate_syntax(tokens, count)) {
            printf("Invalid Syntax!\n");
            // Q53: Still log invalid syntax commands
            add_to_log(original_line);
            for (int i = 0; i < count; i++) {
                if (tokens[i]) free(tokens[i]);
            }
            free(tokens);
            continue;
        }
        
        // Check if command contains log (Q97: check any atomic in sequence)
        int is_log_cmd = 0;
        for (int i = 0; i < count; i++) {
            if (tokens[i] && strcmp(tokens[i], "log") == 0) {
                is_log_cmd = 1;
                break;
            }
        }
        
        if (!is_log_cmd) {
            add_to_log(original_line);
        }
        
        // Parse and execute
        parse_and_execute(tokens, count);
        
        // Cleanup
        for (int i = 0; i < count; i++) {
            if (tokens[i]) free(tokens[i]);
        }
        free(tokens);
    }
    
    return 0;
}