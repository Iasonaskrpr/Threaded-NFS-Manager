#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "Queue.h"
int max_buffer;
int current_buffer;
pthread_mutex_t buffer_lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t buffer_var = PTHREAD_COND_INITIALIZER;
typedef struct sync_info_mem_store {
    char* source_dir;
    char* target_dir;
    char* source_ip;
    char* target_ip;
    int source_port;
    int target_port;
    char* filename;
} info;

typedef struct queue {
    info data;
    struct queue* next;
} queue;
int is_buffer_empty() {
    return current_buffer == 0;
}

int is_buffer_full() {
    return current_buffer == max_buffer;
}
void initialize(queue** q,int max) {
    *q = NULL;
    max_buffer = max;
    current_buffer = 0;
    pthread_mutex_init(&buffer_lock, NULL);
    pthread_cond_init(&buffer_var, NULL);
}
void push(queue** q, const char* source, const char* target, const char* source_ip, const char* target_ip, int source_port, int target_port, const char* filename) {
    pthread_mutex_lock(&buffer_lock);
    while(is_buffer_full()) {
        pthread_cond_wait(&buffer_var, &buffer_lock);
    }
    queue* new = malloc(sizeof(queue));
     if (!new) {
        pthread_mutex_unlock(&buffer_lock);
        return;
    }
    new->data.source_dir = strdup(source);
    new->data.target_dir = strdup(target);
    new->data.source_ip = strdup(source_ip);
    new->data.target_ip = strdup(target_ip);
    new->data.filename = strdup(filename);
    if (!new->data.source_dir || !new->data.target_dir || !new->data.source_ip || !new->data.target_ip) {
        free(new->data.source_dir);
        free(new->data.target_dir);
        free(new->data.source_ip);
        free(new->data.target_ip);
        free(new->data.filename);
        free(new);
        pthread_mutex_unlock(&buffer_lock);
        return;
    }

    new->data.source_port = source_port;
    new->data.target_port = target_port;
    new->next = NULL;
    if (*q == NULL) {
        *q = new;
    } else {
        queue* cur = *q;
        while (cur->next) cur = cur->next;
        cur->next = new;
    }
    current_buffer++;
    pthread_cond_signal(&buffer_var);
    pthread_mutex_unlock(&buffer_lock);
}

int pop(queue** q, char* source, char* target, char* source_ip, char* target_ip, int* source_port, int* target_port,char* filename) {
    pthread_mutex_lock(&buffer_lock);
    while(is_buffer_empty()) pthread_cond_wait(&buffer_var, &buffer_lock);
    queue* temp = *q;
    if (temp->data.target_port == -1) { //Special case for shutdown
        *q = temp->next;
        free(temp);  
        pthread_mutex_unlock(&buffer_lock);
        return -1;  // special return code for shutdown
    }
    strcpy(source, temp->data.source_dir);
    strcpy(target, temp->data.target_dir);
    strcpy(source_ip, temp->data.source_ip);
    strcpy(target_ip, temp->data.target_ip);
    *source_port = temp->data.source_port;
    *target_port = temp->data.target_port;
    strcpy(filename, temp->data.filename);
    *q = temp->next;
    free(temp->data.source_dir);
    free(temp->data.target_dir);
    free(temp->data.source_ip);
    free(temp->data.target_ip);
    free(temp->data.filename);
    free(temp);
    current_buffer--;
    pthread_cond_signal(&buffer_var);
    pthread_mutex_unlock(&buffer_lock);
    return 0;  // successful pop
}
void destroy(queue* q) {
    while (q) {
        queue* temp = q;
        q = q->next;
        free(temp->data.source_dir);
        free(temp->data.target_dir);
        free(temp->data.source_ip);
        free(temp->data.target_ip);
        free(temp);
    }
    pthread_cond_destroy(&buffer_var);
    pthread_mutex_destroy(&buffer_lock);
    max_buffer = 0;
    current_buffer = 0;
}

int is_syncing(queue* q,char* source, char* target, int port, char* ip) {
    pthread_mutex_lock(&buffer_lock);
    queue* cur = q;
    while(cur != NULL) {
        if(strcmp(cur->data.source_dir, source) == 0 && strcmp(cur->data.target_dir, target) == 0 && cur->data.source_port == port && strcmp(cur->data.source_ip, ip) == 0) {
            pthread_mutex_unlock(&buffer_lock);
            return 1;
        }
        cur = cur->next;
    }
    pthread_mutex_unlock(&buffer_lock);
    return 0; 
}
void remove_all_syncing(queue** q, char* source, char* target,int port, char* ip) {
    pthread_mutex_lock(&buffer_lock);
    queue* cur = *q;
    queue* prev = NULL;
    while(cur != NULL) {
        if(strcmp(cur->data.source_dir, source) == 0 && strcmp(cur->data.target_dir, target) == 0 && cur->data.source_port == port && strcmp(cur->data.source_ip, ip) == 0) {
            if(prev == NULL) {
                *q = cur->next; // Remove head
            } else {
                prev->next = cur->next; // Remove current
            }
            free(cur->data.source_dir);
            free(cur->data.target_dir);
            free(cur->data.source_ip);
            free(cur->data.target_ip);
            free(cur);
            if(prev == NULL) {
                cur = *q; // Reset to head
            } else {
                cur = prev->next; // Move to next
            }
            current_buffer--;
        } else {
            prev = cur;
            cur = cur->next;
        }
    }
    pthread_cond_signal(&buffer_var);
    pthread_mutex_unlock(&buffer_lock);
}