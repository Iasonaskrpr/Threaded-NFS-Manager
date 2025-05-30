typedef struct queue queue;
typedef struct sync_info_mem_store info;
void initialize(queue** ,int ); 
void push(queue**, const char* , const char* , const char* , const char* , int , int,const char* );
int pop(queue** , char* , char* , char* , char* , int*, int*,char* );
void destroy(queue* );
void remove_all_syncing(queue** , char* , char* , int, char* );
int is_syncing(queue* , char* , char* , int, char* );