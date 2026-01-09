#include "restaurant.h"

// Event logging functions from Project 3
void time_function(char* timestamp, size_t size) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    snprintf(timestamp, size, "%ld.%06d", tv.tv_sec, (int)tv.tv_usec);
}

void main_loging_function(const char* process_type, int id, const char* action, const char* details) {
    static const char* last_role = NULL;  // Track last role for empty line insertion
    
    char timestamp[32];
    time_function(timestamp, sizeof(timestamp));
    
    char log_line[512];
    snprintf(log_line, sizeof(log_line), "[%s] %s %d %s: %s\n", 
             timestamp, process_type, id, action, details);
    
    // Thread-safe logging: mutex protects file writes and console output
    pthread_mutex_lock(&restaurant->log_mutex);
    
    // Add empty line when role changes (CUSTOMER -> WAITER -> CHEF, etc.)
    if (last_role != NULL && strcmp(last_role, process_type) != 0) {
        if (restaurant->log_file) {
            fprintf(restaurant->log_file, "\n");
            fflush(restaurant->log_file);
        }
        printf("\n");
    }
    last_role = process_type;  // Update last role
    
    if (restaurant->log_file) {
        fprintf(restaurant->log_file, "%s", log_line);
        fflush(restaurant->log_file);  // Immediate write to file
    }
    printf("%s", log_line);
    pthread_mutex_unlock(&restaurant->log_mutex);
}

// Helper function to add empty line to log (for visual separation)
void add_empty_line_to_log(void) {
    pthread_mutex_lock(&restaurant->log_mutex);
    if (restaurant->log_file) {
        fprintf(restaurant->log_file, "\n");
        fflush(restaurant->log_file);
    }
    printf("\n");
    pthread_mutex_unlock(&restaurant->log_mutex);
}

// Customer logging functions
void customer_waiting_function(int customer_id) {
    main_loging_function("CUSTOMER", customer_id, "waiting", "for table");
}

void customer_order_function(int customer_id, const char* order_content) {
    char details[512];
    snprintf(details, sizeof(details), "placed an order: '%s'", order_content);
    main_loging_function("CUSTOMER", customer_id, "placed", details);
}

void customer_eating_function(int customer_id, int delay_seconds) {
    char details[256];
    snprintf(details, sizeof(details), "eating (will finish in %d seconds)", delay_seconds);
    main_loging_function("CUSTOMER", customer_id, "eating", details);
}

// Chef logging functions
void chef_order_from_customer(int chef_id, const char* order_content) {
    char details[512];
    snprintf(details, sizeof(details), "'%s'", order_content);
    main_loging_function("CHEF", chef_id, "received", details);
}

void chef_completed_order(int chef_id, const char* order_content) {
    char details[512];
    snprintf(details, sizeof(details), "'%s'", order_content);
    main_loging_function("CHEF", chef_id, "completed", details);
}

void chef_cooking(int chef_id, int delay_seconds) {
    char details[256];
    snprintf(details, sizeof(details), "cooking (will finish in %d seconds)", delay_seconds);
    main_loging_function("CHEF", chef_id, "cooking", details);
}

// Waiter logging functions
void waiter_seated_customer(int waiter_id, int customer_id, int table_id) {
    char details[256];
    snprintf(details, sizeof(details), "seated customer %d at table %d", customer_id, table_id);
    main_loging_function("WAITER", waiter_id, "seated", details);
}

void waiter_delivered_menu(int waiter_id) {
    main_loging_function("WAITER", waiter_id, "delivered", "menu to customer");
}

void waiter_delivered_order(int waiter_id, const char* order_content) {
    char details[512];
    snprintf(details, sizeof(details), "'%s'", order_content);
    main_loging_function("WAITER", waiter_id, "delivered", details);
}

void waiter_now_delivering(int waiter_id, int delay_seconds) {
    char details[256];
    snprintf(details, sizeof(details), "delivering order (will finish in %d seconds)", delay_seconds);
    main_loging_function("WAITER", waiter_id, "delivering", details);
}

