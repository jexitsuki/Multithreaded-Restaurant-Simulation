#include "restaurant.h"

void* customer_thread(void* arg) {
    Customer* c = (Customer*)arg;
    int id = c->id;
    
    customer_waiting_function(id);
    
    if (waiting_queue_enqueue(restaurant->waiting_queue, c) != 0) {
        return NULL;
    }
    
    pthread_mutex_lock(&restaurant->waiting_count_mutex);
    restaurant->waiting_count++;
    pthread_mutex_unlock(&restaurant->waiting_count_mutex);
    
    while (!c->seated) {
        usleep(10000);
    }
    
    usleep(rand() % 200000 + 100000);
    
    Order* o = malloc(sizeof(Order));
    if (o == NULL) {
        return NULL;
    }
    
    o->oid = id;
    o->cust_id = id;
    o->tid = c->tid;
    snprintf(o->items, sizeof(o->items), "Order from Customer %d", id);
    o->done = false;
    
    c->oid = o->oid;
    c->ordered = true;
    
    if (order_queue_enqueue(restaurant->order_queue, o) != 0) {
        free(o);
        return NULL;
    }
    
    pthread_mutex_lock(&restaurant->orders_mutex);
    restaurant->placed++;
    pthread_mutex_unlock(&restaurant->orders_mutex);
    
    customer_order_function(id, o->items);
    
    // Wait for meal delivery using condition variable (waiter signals when ready)
    pthread_mutex_lock(&c->meal_mutex);
    while (!c->got_food) {
        pthread_cond_wait(&c->meal_ready, &c->meal_mutex);  // Releases mutex, waits for signal
    }
    pthread_mutex_unlock(&c->meal_mutex);
    
    int eating_time = (rand() % 500000 + 200000) / 1000000;
    customer_eating_function(id, eating_time);
    usleep(rand() % 500000 + 200000);
    
    // Release table semaphore (allow another customer to be seated)
    sem_post(&restaurant->tables_sem);
    
    // Mark table as available (thread-safe)
    pthread_mutex_lock(&restaurant->restaurant_mutex);
    restaurant->tables[c->tid].available = true;
    restaurant->tables[c->tid].cust_id = -1;
    pthread_mutex_unlock(&restaurant->restaurant_mutex);
    
    return NULL;
}

void* waiter_thread(void* arg) {
    int wid = *(int*)arg;
    free(arg);
    
    while (1) {
        pthread_mutex_lock(&restaurant->restaurant_mutex);
        bool open = restaurant->running;
        pthread_mutex_unlock(&restaurant->restaurant_mutex);
        
        pthread_mutex_lock(&restaurant->orders_mutex);
        int pending = restaurant->placed - restaurant->done;
        pthread_mutex_unlock(&restaurant->orders_mutex);
        
        pthread_mutex_lock(&restaurant->waiting_count_mutex);
        int waiting = restaurant->waiting_count;
        pthread_mutex_unlock(&restaurant->waiting_count_mutex);
        
        // Exit condition: restaurant closed, no waiting customers, no pending orders
        if (!open && waiting == 0 && pending == 0) {
            break;
        }
        
        // Prioritize seating waiting customers over delivering orders
        Customer* cust = waiting_queue_dequeue(restaurant->waiting_queue);
        if (cust != NULL) {
            // Check if restaurant is still open before waiting for table
            pthread_mutex_lock(&restaurant->restaurant_mutex);
            bool still_open = restaurant->running;
            pthread_mutex_unlock(&restaurant->restaurant_mutex);
            
            // Only try to seat customer if restaurant is open
            if (still_open) {
                // Wait for table to become available (blocks until semaphore > 0)
                sem_wait(&restaurant->tables_sem);
                
                // Double-check restaurant is still open after waiting
                pthread_mutex_lock(&restaurant->restaurant_mutex);
                still_open = restaurant->running;
                pthread_mutex_unlock(&restaurant->restaurant_mutex);
                
                if (still_open) {
                    int tid = -1;
                    pthread_mutex_lock(&restaurant->restaurant_mutex);
                    for (int i = 0; i < restaurant->table_count; i++) {
                        if (restaurant->tables[i].available) {
                            tid = i;
                            restaurant->tables[i].available = false;
                            restaurant->tables[i].cust_id = cust->id;
                            break;
                        }
                    }
                    pthread_mutex_unlock(&restaurant->restaurant_mutex);
                    
                    if (tid >= 0) {
                        cust->tid = tid;
                        cust->seated = true;
                        
                        pthread_mutex_lock(&restaurant->waiting_count_mutex);
                        restaurant->waiting_count--;
                        pthread_mutex_unlock(&restaurant->waiting_count_mutex);
                        
                        waiter_seated_customer(wid, cust->id, tid);
                        waiter_delivered_menu(wid);
                        usleep(50000);
                    } else {
                        // Table was taken by another waiter, return semaphore and re-enqueue customer
                        sem_post(&restaurant->tables_sem);
                        waiting_queue_enqueue(restaurant->waiting_queue, cust);
                    }
                } else {
                    // Restaurant closed while waiting, return semaphore and re-enqueue customer
                    sem_post(&restaurant->tables_sem);
                    waiting_queue_enqueue(restaurant->waiting_queue, cust);
                }
            } else {
                // Restaurant closed, put customer back in queue
                waiting_queue_enqueue(restaurant->waiting_queue, cust);
            }
        } else {
            // No waiting customers, check for completed orders to deliver
            Order* done_order = completed_queue_dequeue(restaurant->completed_queue);
        if (done_order != NULL) {
            waiter_now_delivering(wid, 2);
            usleep(2000000);
            
            pthread_mutex_lock(&restaurant->customers_mutex);
            if (done_order->cust_id < restaurant->total_cust && 
                restaurant->customers[done_order->cust_id] != NULL) {
                Customer* c = restaurant->customers[done_order->cust_id];
                // Signal customer that meal is ready (wakes up waiting customer thread)
                pthread_mutex_lock(&c->meal_mutex);
                c->got_food = true;
                pthread_cond_signal(&c->meal_ready);  // Wake up customer waiting on condition
                pthread_mutex_unlock(&c->meal_mutex);
                
                waiter_delivered_order(wid, done_order->items);
            }
            pthread_mutex_unlock(&restaurant->customers_mutex);
            
            free(done_order);
            }
        }
        
        // Check exit condition again after processing (avoid unnecessary loops)
        if (!open) {
            pthread_mutex_lock(&restaurant->orders_mutex);
            pending = restaurant->placed - restaurant->done;
            pthread_mutex_unlock(&restaurant->orders_mutex);
            
            pthread_mutex_lock(&restaurant->waiting_count_mutex);
            waiting = restaurant->waiting_count;
            pthread_mutex_unlock(&restaurant->waiting_count_mutex);
            
            if (waiting == 0 && pending == 0) {
                break;
            }
        }
        
        usleep(50000);
    }
    
    return NULL;
}

void* chef_thread(void* arg) {
    int cid = *(int*)arg;
    free(arg);
    
    while (1) {
        pthread_mutex_lock(&restaurant->restaurant_mutex);
        bool open = restaurant->running;
        pthread_mutex_unlock(&restaurant->restaurant_mutex);
        
        pthread_mutex_lock(&restaurant->orders_mutex);
        int pending = restaurant->placed - restaurant->done;
        pthread_mutex_unlock(&restaurant->orders_mutex);
        
        // Exit condition: restaurant closed and no pending orders
        if (!open && pending == 0) {
            break;
        }
        
        Order* o = order_queue_dequeue(restaurant->order_queue);
        if (o != NULL) {
            chef_order_from_customer(cid, o->items);
            
            int cook_time = (rand() % 400000 + 200000) / 1000000;
            chef_cooking(cid, cook_time);
            usleep(rand() % 400000 + 200000);
            
            o->done = true;
            completed_queue_enqueue(restaurant->completed_queue, o);
            
            pthread_mutex_lock(&restaurant->orders_mutex);
            restaurant->done++;
            pthread_mutex_unlock(&restaurant->orders_mutex);
            
            chef_completed_order(cid, o->items);
        }
    }
    
    return NULL;
}

