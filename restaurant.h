#ifndef RESTAURANT_H
#define RESTAURANT_H

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>
#include <stdbool.h>
#include <time.h>
#include <string.h>
#include <sys/time.h>

// Data structures
typedef struct {
    int id; //　customer
    int tid; // table
    int oid; // order
    bool seated; // whether customer is seated or not
    bool ordered; // whether customer has ordered or not
    bool got_food; // whether customer has received the foods or not
    pthread_mutex_t meal_mutex; // Mutex protecting meal state // A lock that ensure only one thread at a time can access the customer's meal state.
    pthread_cond_t meal_ready; // Condition variable: signals when meal is ready
} Customer;

typedef struct {
    int tid;
    bool available;
    int cust_id;
} Table;

typedef struct {
    int oid;
    int cust_id;
    int tid;
    char items[256];
    bool done;
} Order;

// Queue structures
typedef struct {
    Customer** customers;
    int head, tail, count, max;
    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
} WaitingQueue;

typedef struct {
    Order** orders;
    int front, rear, size, max_size;
    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
} OrderQueue;

typedef struct {
    Order** orders;
    int front, rear, count, cap;
    pthread_mutex_t mutex;
    pthread_cond_t not_empty, not_full;
} CompletedQueue;

// Restaurant state
typedef struct {
    Table* tables;
    int table_count;
    sem_t tables_sem;
    
    WaitingQueue* waiting_queue;
    OrderQueue* order_queue;
    CompletedQueue* completed_queue;
    
    int total_cust;
    int chef_count;
    Customer** customers;
    pthread_mutex_t customers_mutex;
    
    int waiting_count;
    int placed;
    int done;
    pthread_mutex_t waiting_count_mutex;
    pthread_mutex_t orders_mutex;
    
    bool running;
    pthread_mutex_t restaurant_mutex;
    
    FILE* log_file;
    pthread_mutex_t log_mutex;
} Restaurant;

// Global restaurant instance
extern Restaurant* restaurant;

// Queue function declarations
WaitingQueue* waiting_queue_init(int max);
int waiting_queue_enqueue(WaitingQueue* q, Customer* customer);
Customer* waiting_queue_dequeue(WaitingQueue* q);
void waiting_queue_destroy(WaitingQueue* q);

OrderQueue* order_queue_init(int max_size);
int order_queue_enqueue(OrderQueue* q, Order* order);
Order* order_queue_dequeue(OrderQueue* q);
void order_queue_destroy(OrderQueue* q);

CompletedQueue* completed_queue_init(int cap);
int completed_queue_enqueue(CompletedQueue* q, Order* order);
Order* completed_queue_dequeue(CompletedQueue* q);
void completed_queue_destroy(CompletedQueue* q);

// Logging function declarations
void time_function(char* timestamp, size_t size);
void main_loging_function(const char* process_type, int id, const char* action, const char* details);
void add_empty_line_to_log(void);
void customer_waiting_function(int customer_id);
void customer_order_function(int customer_id, const char* order_content);
void customer_eating_function(int customer_id, int delay_seconds);
void chef_order_from_customer(int chef_id, const char* order_content);
void chef_completed_order(int chef_id, const char* order_content);
void chef_cooking(int chef_id, int delay_seconds);
void waiter_seated_customer(int waiter_id, int customer_id, int table_id);
void waiter_delivered_menu(int waiter_id);
void waiter_delivered_order(int waiter_id, const char* order_content);
void waiter_now_delivering(int waiter_id, int delay_seconds);

// Thread function declarations
void* customer_thread(void* arg);
void* waiter_thread(void* arg);
void* chef_thread(void* arg);

// Restaurant management
Restaurant* restaurant_init(int table_count, int wait_cap, 
                            int order_cap, int done_cap,
                            const char* log_filename);

#endif

