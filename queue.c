#include "restaurant.h"

// Waiting Queue implementations
WaitingQueue* waiting_queue_init(int max) {
    WaitingQueue* q = malloc(sizeof(WaitingQueue));
    if (q == NULL) return NULL;
    
    q->customers = malloc(sizeof(Customer*) * max);
    if (q->customers == NULL) {
        free(q);
        return NULL;
    }
    
    q->head = 0;
    q->tail = -1;
    q->count = 0;
    q->max = max;
    pthread_mutex_init(&q->mutex, NULL);
    pthread_cond_init(&q->not_empty, NULL);
    pthread_cond_init(&q->not_full, NULL);
    
    return q;
}

int waiting_queue_enqueue(WaitingQueue* q, Customer* customer) {
    if (q == NULL || customer == NULL) return -1;
    
    pthread_mutex_lock(&q->mutex);
    
    // Wait if queue is full (bounded buffer - prevents overflow)
    while (q->count >= q->max) {
        pthread_cond_wait(&q->not_full, &q->mutex);
    }
    
    // Circular buffer: wrap around when tail reaches max
    q->tail = (q->tail + 1) % q->max;
    q->customers[q->tail] = customer;
    q->count++;
    pthread_cond_signal(&q->not_empty);  // Signal waiting dequeue threads
    
    pthread_mutex_unlock(&q->mutex);
    return 0;
}

Customer* waiting_queue_dequeue(WaitingQueue* q) {
    if (q == NULL) return NULL;
    
    pthread_mutex_lock(&q->mutex);
    // Wait if queue is empty (blocking until data available or restaurant closes)
    while (q->count == 0) {
        // Check if restaurant is closed - if so, return NULL instead of blocking forever
        if (restaurant != NULL) {
            pthread_mutex_lock(&restaurant->restaurant_mutex);
            bool open = restaurant->running;
            pthread_mutex_unlock(&restaurant->restaurant_mutex);
            if (!open) {
                pthread_mutex_unlock(&q->mutex);
                return NULL;
            }
        }
        pthread_cond_wait(&q->not_empty, &q->mutex);
    }
    
    // Circular buffer: wrap around when head reaches max
    Customer* c = q->customers[q->head];
    q->head = (q->head + 1) % q->max;
    q->count--;
    pthread_cond_signal(&q->not_full);  // Signal waiting enqueue threads
    
    pthread_mutex_unlock(&q->mutex);
    return c;
}

void waiting_queue_destroy(WaitingQueue* q) {
    if (q == NULL) return;
    
    pthread_mutex_destroy(&q->mutex);
    pthread_cond_destroy(&q->not_empty);
    pthread_cond_destroy(&q->not_full);
    free(q->customers);
    free(q);
}

// Order Queue implementations
OrderQueue* order_queue_init(int max_size) {
    OrderQueue* q = (OrderQueue*)malloc(sizeof(OrderQueue));
    if (!q) return NULL;
    
    q->orders = (Order**)malloc(sizeof(Order*) * max_size);
    if (!q->orders) {
        free(q);
        return NULL;
    }
    
    q->front = 0;
    q->rear = -1;
    q->size = 0;
    q->max_size = max_size;
    pthread_mutex_init(&q->mutex, NULL);
    pthread_cond_init(&q->not_empty, NULL);
    pthread_cond_init(&q->not_full, NULL);
    
    return q;
}

int order_queue_enqueue(OrderQueue* q, Order* order) {
    if (q == NULL || order == NULL) return -1;
    
    pthread_mutex_lock(&q->mutex);
    while (q->size >= q->max_size) {
        pthread_cond_wait(&q->not_full, &q->mutex);
    }
    
    q->rear = (q->rear + 1) % q->max_size;
    q->orders[q->rear] = order;
    q->size++;
    pthread_cond_signal(&q->not_empty);
    pthread_mutex_unlock(&q->mutex);
    
    return 0;
}

Order* order_queue_dequeue(OrderQueue* q) {
    if (!q) return NULL;
    
    pthread_mutex_lock(&q->mutex);
    while (q->size == 0) {
        // Check if restaurant is closed - if so, return NULL instead of blocking forever
        if (restaurant != NULL) {
            pthread_mutex_lock(&restaurant->restaurant_mutex);
            bool open = restaurant->running;
            pthread_mutex_unlock(&restaurant->restaurant_mutex);
            if (!open) {
                pthread_mutex_unlock(&q->mutex);
                return NULL;
            }
        }
        pthread_cond_wait(&q->not_empty, &q->mutex);
    }
    
    Order* o = q->orders[q->front];
    q->front = (q->front + 1) % q->max_size;
    q->size--;
    pthread_cond_signal(&q->not_full);
    pthread_mutex_unlock(&q->mutex);
    
    return o;
}

void order_queue_destroy(OrderQueue* q) {
    if (q == NULL) return;
    
    pthread_mutex_destroy(&q->mutex);
    pthread_cond_destroy(&q->not_empty);
    pthread_cond_destroy(&q->not_full);
    if (q->orders) free(q->orders);
    free(q);
}

// Completed Queue implementations
CompletedQueue* completed_queue_init(int cap) {
    CompletedQueue* q = malloc(sizeof(CompletedQueue));
    if (q == NULL) return NULL;
    
    q->orders = malloc(sizeof(Order*) * cap);
    if (q->orders == NULL) {
        free(q);
        return NULL;
    }
    
    q->front = 0;
    q->rear = -1;
    q->count = 0;
    q->cap = cap;
    pthread_mutex_init(&q->mutex, NULL);
    pthread_cond_init(&q->not_empty, NULL);
    pthread_cond_init(&q->not_full, NULL);
    
    return q;
}

int completed_queue_enqueue(CompletedQueue* q, Order* order) {
    if (q == NULL || order == NULL) return -1;
    
    pthread_mutex_lock(&q->mutex);
    while (q->count >= q->cap) {
        pthread_cond_wait(&q->not_full, &q->mutex);
    }
    
    q->rear = (q->rear + 1) % q->cap;
    q->orders[q->rear] = order;
    q->count++;
    pthread_cond_signal(&q->not_empty);
    pthread_mutex_unlock(&q->mutex);
    
    return 0;
}

Order* completed_queue_dequeue(CompletedQueue* q) {
    if (q == NULL) return NULL;
    
    pthread_mutex_lock(&q->mutex);
    while (q->count == 0) {
        // Check if restaurant is closed - if so, return NULL instead of blocking forever
        if (restaurant != NULL) {
            pthread_mutex_lock(&restaurant->restaurant_mutex);
            bool open = restaurant->running;
            pthread_mutex_unlock(&restaurant->restaurant_mutex);
            if (!open) {
                pthread_mutex_unlock(&q->mutex);
                return NULL;
            }
        }
        pthread_cond_wait(&q->not_empty, &q->mutex);
    }
    
    Order* o = q->orders[q->front];
    q->front = (q->front + 1) % q->cap;
    q->count--;
    pthread_cond_signal(&q->not_full);
    pthread_mutex_unlock(&q->mutex);
    
    return o;
}

void completed_queue_destroy(CompletedQueue* q) {
    if (q == NULL) return;
    
    pthread_mutex_destroy(&q->mutex);
    pthread_cond_destroy(&q->not_empty);
    pthread_cond_destroy(&q->not_full);
    free(q->orders);
    free(q);
}

