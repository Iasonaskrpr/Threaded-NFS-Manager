#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int max_buffer;
int current_buffer;
typedef struct sync_info_mem_store {
    char* source_dir;
    char* target_dir;
    char* source_ip;
    char* target_ip;
    int source_port;
    int target_port;
} info;

typedef struct queue {
    info data;
    struct queue* next;
} queue;
void initialize(queue** q,int max) {
    *q = NULL;
    max_buffer = max;
    current_buffer = 0;
}
void push(queue** q, const char* source, const char* target, const char* source_ip, const char* target_ip, int source_port, int target_port) {
    if (current_buffer >= max_buffer) return;
    current_buffer++;
    queue* new = malloc(sizeof(queue));
    if (!new) return;
    new->data.source_dir = strdup(source);
    new->data.target_dir = strdup(target);
    new->data.source_ip = strdup(source_ip);
    new->data.target_ip = strdup(target_ip);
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
}

void pop(queue** q, char* source, char* target, char* source_ip, char* target_ip, int* source_port, int* target_port) {
    if (*q == NULL) return;
    current_buffer--;
    queue* temp = *q;
    strcpy(source, temp->data.source_dir);
    strcpy(target, temp->data.target_dir);
    strcpy(source_ip, temp->data.source_ip);
    strcpy(target_ip, temp->data.target_ip);
    *source_port = temp->data.source_port;
    *target_port = temp->data.target_port;
    *q = temp->next;
    free(temp->data.source_dir);
    free(temp->data.target_dir);
    free(temp->data.source_ip);
    free(temp->data.target_ip);
    free(temp);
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
    current_buffer = 0;
}
int is_buffer_empty(queue* q) {
    return q == 0;
}
int is_buffer_full(queue* q) {
    return current_buffer == max_buffer;
}
