typedef struct queue queue;
typedef struct sync_info_mem_store info;
void initialize(queue** ,int ); 
void push(queue**, const char* , const char* , const char* , const char* , int , int );
void pop(queue** , char* , char* , char* , char* , int*, int* );
void destroy(queue* );
int is_buffer_empty(queue* );
int is_buffer_full(queue* );
