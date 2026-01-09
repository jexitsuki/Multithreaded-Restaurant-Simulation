#include "restaurant.h"

/**
 * Main function for Restaurant Simulation
 * 
 * This program simulates a restaurant with multiple threads:
 * - Customer threads: Arrive, wait for table, order, eat, leave
 * - Waiter threads: Seat customers, deliver menus, deliver completed orders
 * - Chef threads: Process orders, cook food, complete orders
 * 
 * Usage: ./restaurant [tables] [waiters] [chefs] [customers] [logfile]
 */
int main(int argc, char* argv[]) {
    // Initialize random number generator for random delays
    srand(time(NULL));
    

    // STEP 1: Set default simulation parameters
    int tables = 5;           // Number of tables in restaurant
    int waiters = 2;          // Number of waiter threads
    int chefs = 2;            // Number of chef threads
    int customers = 10;       // Total number of customer threads
    int wait_cap = 20;        // Capacity of waiting queue
    int order_cap = 30;       // Capacity of order queue
    int done_cap = 30;        // Capacity of completed orders queue
    const char* log_file = "restaurant.log";  // Default log file name
    
    // Parse command-line arguments (optional parameters)
    // Format: ./restaurant [tables] [waiters] [chefs] [customers] [logfile]
    if (argc > 1) tables = atoi(argv[1]);          // Override number of tables
    if (argc > 2) waiters = atoi(argv[2]);           // Override number of waiters
    if (argc > 3) chefs = atoi(argv[3]);            // Override number of chefs
    if (argc > 4) customers = atoi(argv[4]);       // Override number of customers
    if (argc > 5) log_file = argv[5];               // Override log file name
    

    // STEP 2: Initialize the restaurant
    // Create restaurant structure with tables, queues, and synchronization primitives
    restaurant = restaurant_init(tables, wait_cap, order_cap, 
                                 done_cap, log_file);
    if (restaurant == NULL) {
        fprintf(stderr, "Failed to initialize restaurant\n");
        return 1;
    }
    
    // Store number of chefs for waiter thread exit condition
    restaurant->chef_count = chefs;
    
    // Print simulation configuration
    printf("Restaurant opened: %d tables, %d waiters, %d chefs, %d customers\n", 
           tables, waiters, chefs, customers);
    

    // STEP 3: Create waiter threads
    // Allocate memory for waiter thread IDs
    pthread_t* waiter_threads = malloc(sizeof(pthread_t) * waiters);
    
    // Create each waiter thread
    for (int i = 0; i < waiters; i++) {
        // Allocate memory for waiter ID (passed to thread function)
        int* wid = malloc(sizeof(int));
        *wid = i;  // Assign waiter ID (0, 1, 2, ...)
        
        // Create waiter thread - it will run waiter_thread() function
        pthread_create(&waiter_threads[i], NULL, waiter_thread, wid);
    }
    

    // STEP 4: Create chef threads
    // Allocate memory for chef thread IDs
    pthread_t* chef_threads = malloc(sizeof(pthread_t) * chefs);
    
    // Create each chef thread
    for (int i = 0; i < chefs; i++) {
        // Allocate memory for chef ID (passed to thread function)
        int* cid = malloc(sizeof(int));
        *cid = i;  // Assign chef ID (0, 1, 2, ...)
        
        // Create chef thread - it will run chef_thread() function
        pthread_create(&chef_threads[i], NULL, chef_thread, cid);
    }
    

    // STEP 5: Create customer threads
    // Allocate memory for customer thread IDs and customer structures
    pthread_t* customer_threads = malloc(sizeof(pthread_t) * customers);
    Customer** cust_list = malloc(sizeof(Customer*) * customers);
    
    // Store customer list in restaurant for waiter access
    restaurant->customers = cust_list;
    restaurant->total_cust = customers;
    
    // Create each customer thread with staggered arrival times
    for (int i = 0; i < customers; i++) {
        // Allocate memory for customer structure
        Customer* c = malloc(sizeof(Customer));
        
        // Initialize customer state
        c->id = i;                    // Customer ID (0, 1, 2, ...)
        c->tid = -1;                  // Table ID (not seated yet)
        c->oid = -1;                  // Order ID (no order yet)
        c->seated = false;            // Not seated initially
        c->ordered = false;           // Hasn't placed order yet
        c->got_food = false;          // Hasn't received meal yet
        
        // Initialize mutex and condition variable for meal delivery synchronization
        pthread_mutex_init(&c->meal_mutex, NULL);
        pthread_cond_init(&c->meal_ready, NULL);
        
        // Store customer in list
        cust_list[i] = c;
        
        // Create customer thread - it will run customer_thread() function
        pthread_create(&customer_threads[i], NULL, customer_thread, c);
        
        // Random delay before next customer arrives (100-400ms)
        // This simulates random customer arrivals
        usleep(rand() % 300000 + 100000);
    }
    
    // STEP 6: Wait for all customers to complete
    // Join all customer threads - wait until each customer finishes
    // (arrives, gets seated, orders, eats, leaves)
    for (int i = 0; i < customers; i++) {
        pthread_join(customer_threads[i], NULL);
    }
    
    // STEP 7: Signal restaurant closure and wait for staff threads
    // Set restaurant to closed state (thread-safe)
    pthread_mutex_lock(&restaurant->restaurant_mutex);
    restaurant->running = false;  // Signal waiters and chefs to exit
    pthread_mutex_unlock(&restaurant->restaurant_mutex);
    
    // Wake up all threads waiting on queues (so they can check exit condition)
    pthread_mutex_lock(&restaurant->waiting_queue->mutex);
    pthread_cond_broadcast(&restaurant->waiting_queue->not_empty);
    pthread_mutex_unlock(&restaurant->waiting_queue->mutex);
    
    pthread_mutex_lock(&restaurant->order_queue->mutex);
    pthread_cond_broadcast(&restaurant->order_queue->not_empty);
    pthread_mutex_unlock(&restaurant->order_queue->mutex);
    
    pthread_mutex_lock(&restaurant->completed_queue->mutex);
    pthread_cond_broadcast(&restaurant->completed_queue->not_empty);
    pthread_mutex_unlock(&restaurant->completed_queue->mutex);
    
    // Wake up any waiters waiting on table semaphore (post enough times for all waiters)
    // This ensures waiters blocked on sem_wait() can wake up and check exit condition
    for (int i = 0; i < waiters; i++) {
        sem_post(&restaurant->tables_sem);
    }
    
    // Wait for all waiter threads to finish
    // They will exit when restaurant is closed and no customers/orders remain
    for (int i = 0; i < waiters; i++) {
        pthread_join(waiter_threads[i], NULL);
    }
    
    // Wait for all chef threads to finish
    // They will exit when restaurant is closed and no orders remain
    for (int i = 0; i < chefs; i++) {
        pthread_join(chef_threads[i], NULL);
    }
    
    // STEP 8: Cleanup - Free all allocated resources
    // Destroy customer mutexes and condition variables
    for (int i = 0; i < customers; i++) {
        pthread_mutex_destroy(&cust_list[i]->meal_mutex);
        pthread_cond_destroy(&cust_list[i]->meal_ready);
        free(cust_list[i]);  // Free customer structure
    }
    
    // Free thread ID arrays
    free(customer_threads);
    free(waiter_threads);
    free(chef_threads);
    free(cust_list);
    
    // STEP 9: Print final statistics and close log file
    // Display simulation results
    printf("\nSimulation complete: %d orders placed, %d orders completed\n",
           restaurant->placed, restaurant->done);
    printf("Log file: %s\n", log_file);
    
    // Close log file if it was opened
    if (restaurant->log_file) {
        fclose(restaurant->log_file);
    }
    
    // Destroy log mutex
    pthread_mutex_destroy(&restaurant->log_mutex);
    
    return 0;
}
