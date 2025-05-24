typedef struct queue queue;
typedef struct sync_info_mem_store info;
void initialize(queue** ,int ); 
void push(queue**, const char* , const char* , const char* , const char* , int , int );
int pop(queue** , char* , char* , char* , char* , int*, int* );
void destroy(queue* );
