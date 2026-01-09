#include "restaurant.h"

Restaurant* restaurant = NULL;

Restaurant* restaurant_init(int table_count, int wait_cap, 
                            int order_cap, int done_cap,
                            const char* log_filename) {
    Restaurant* r = malloc(sizeof(Restaurant));
    if (r == NULL) return NULL;
    
    r->tables = malloc(sizeof(Table) * table_count);
    if (r->tables == NULL) {
        free(r);
        return NULL;
    }
    
    for (int i = 0; i < table_count; i++) {
        r->tables[i].tid = i;
        r->tables[i].available = true;
        r->tables[i].cust_id = -1;
    }
    
    r->table_count = table_count;
    // Initialize semaphore: counting semaphore limits table access to table_count
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    sem_init(&r->tables_sem, 0, table_count);
    #pragma GCC diagnostic pop
    
    r->waiting_queue = waiting_queue_init(wait_cap);
    r->order_queue = order_queue_init(order_cap);
    r->completed_queue = completed_queue_init(done_cap);
    
    if (!r->waiting_queue || !r->order_queue || !r->completed_queue) {
        return NULL;
    }
    
    r->total_cust = 0;
    r->chef_count = 0;
    r->customers = NULL;
    pthread_mutex_init(&r->customers_mutex, NULL);
    r->waiting_count = 0;
    r->placed = 0;
    r->done = 0;
    pthread_mutex_init(&r->waiting_count_mutex, NULL);
    pthread_mutex_init(&r->orders_mutex, NULL);
    r->running = true;
    pthread_mutex_init(&r->restaurant_mutex, NULL);
    
    r->log_file = fopen(log_filename, "w");
    pthread_mutex_init(&r->log_mutex, NULL);
    
    return r;
}

