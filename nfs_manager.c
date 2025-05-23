#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <time.h>
#include "Queue.h"
#include <pthread.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <ctype.h>

#define BUF_SIZE 8192
queue* buffer = NULL; 
// Declaration of thread condition variable
pthread_cond_t cond1 = PTHREAD_COND_INITIALIZER;
// declaring mutex
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int waiting = 0; // Number of threads waiting for the condition variable
//Reads a single line from the config file and keeps track of index
int safe_write(int fd,const void* buffer,int length){
    int total_written = 0;
    const char *buf = buffer;
    int written;
    while (total_written < length) {
        written = write(fd, buf + total_written, length - total_written);
        if (written < 0) {
            perror("write failed");
            return -1;
        }
        total_written += written;
    }
    return total_written;
}
void read_config_line(char* source,char* target,char* source_ip,char* source_port,char* target_ip,char* target_port,char* config,int* i){
    int ind=0;
    while(config[*i] != '@'){
        source[ind] = config[*i];
        ind++;
        (*i)++;
    }
    source[ind] = '\0';
    (*i)++;
    ind = 0;
    while(config[*i] != ':'){
        source_ip[ind] = config[*i];
        ind++;
        (*i)++;
    }
    source_ip[ind] = '\0';
    (*i)++;
    ind = 0;
    while(config[*i] != ' '){
        source_port[ind] = config[*i];
        ind++;
        (*i)++;
    }
    ind = 0;
    (*i)++;
    while(config[*i] != '@'){
        target[ind] = config[*i];
        ind++;
        (*i)++;
    }
    target[ind] = '\0';
    (*i)++;
    ind = 0;
    while(config[*i] != ':'){
        target_ip[ind] = config[*i];
        ind++;
        (*i)++;
    }
    target_ip[ind] = '\0';
    (*i)++;
    ind = 0;
    while(config[*i] != '\n'&& config[*i] != '\0'){
        target_port[ind] = config[*i];
        ind++;
        (*i)++;
    }
    target_port[ind] = '\0';
    (*i)++;
}
void *worker(void* argc){
    char source[1024];
    char source_ip[1024];
    int source_port;
    int target_port;
    char target[1024];
    char target_ip[1024];
    int sockfd,sockfd_target;
    char command[2048];

    struct sockaddr_in serv_addr,serv_addr_target;
    struct sockaddr *serv_addr_target_ptr = (struct sockaddr*)&serv_addr_target;
    struct sockaddr *serv_addr_ptr = (struct sockaddr*)&serv_addr;
    pthread_mutex_lock(&lock);
    while(is_buffer_empty(buffer)){
        waiting++;
        pthread_cond_wait(&cond1, &lock);
        waiting--;
    }
    pop(&buffer, source, target, source_ip, target_ip, &source_port, &target_port);
    pthread_mutex_unlock(&lock);
    if((sockfd = socket(AF_INET, SOCK_STREAM, 0)) == -1){
        perror("Error creating socket");
        exit(EXIT_FAILURE);
    }
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(source_port);
    serv_addr.sin_addr.s_addr = inet_addr(source_ip);
    if(connect(sockfd, serv_addr_ptr, sizeof(serv_addr)) == -1){
        perror("Error connecting to socket");
        exit(EXIT_FAILURE);
    }
    snprintf(command, sizeof(command), "PULL %s\n", source);  // Add \n
    safe_write(sockfd, command, strlen(command));

    
}
int main(int argc, char* argv[]){
    int socket_number,sock;
    struct sockaddr_in server,client;
    struct sockaddr *server_ptr = (struct sockaddr*)&server;
    struct sockaddr *client_ptr = (struct sockaddr*)&client;
    socklen_t client_len = sizeof(client);
    int thread_limit = 0;
    struct hostent * rem ;
    char *logfile = NULL; //Used to store logfile
    char *configfile = NULL; //Used to store configfile
    int buffer_size = 0;
    char buffer[1024];
    char config_buf[BUF_SIZE]; //Will be used to read config file
    int fd_config;
    int fd_log;
    int config_length = 0;
    int config_index = 0;
    int read_bytes;
    for(int i = 1; i<argc;i+=2){
        if(!strcmp(argv[i],"-l")){
            logfile = argv[i+1];
        }
        else if(!strcmp(argv[i],"-c")){
            configfile = argv[i+1];
        }
        else if(!strcmp(argv[i],"-n")){
            thread_limit = atoi(argv[i+1]);
        }
        else if(!strcmp(argv[i],"-p")){
            socket_number = atoi(argv[i+1]);
            if(socket_number < 1024 || socket_number > 65535){
                fprintf(stderr, "Port number must be between 1024 and 65535\n");
                exit(EXIT_FAILURE);
            }
        }
        else if(!strcmp(argv[i],"-b")){
            buffer_size = atoi(argv[i+1]);
        }
        else{
            fprintf(stderr, "Correct use: %s -l <logfile> -c <configfile> -n <worker_limit> -p <port> -b <buffer_size>\n", argv[0]);
            exit(EXIT_FAILURE);
        }
    }
    if(logfile == NULL || configfile == NULL|| socket_number == 0 || buffer_size == 0){
        fprintf(stderr, "Correct use: %s -l <logfile> -c <configfile> -n <worker_limit> -p <port> -b <buffer_size>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    if(thread_limit == 0){
        thread_limit = 5;
    }
    pthread_t *thread_handles = malloc(thread_limit * sizeof(pthread_t));
    fd_config = open(configfile, O_RDONLY);
    if(fd_config == -1){
        perror("Error opening config file");
        exit(EXIT_FAILURE);
    }
    while((read_bytes = read(fd_config,config_buf,BUF_SIZE)) < 0){
        config_length += read_bytes;
        if(read_bytes == -1){
            perror("Error reading config file");
            exit(EXIT_FAILURE);
        }
    }

    fd_log = open(logfile, O_RDWR | O_CREAT|O_TRUNC, 0644);
    if(fd_log == -1){
        perror("Error opening log file");
        exit(EXIT_FAILURE);
    }
    //Set up socket to communicate with console
    server.sin_family = AF_INET;
    server.sin_port = htons(socket_number);
    server.sin_addr.s_addr = htonl(INADDR_ANY);
    if((sock = socket(AF_INET, SOCK_STREAM, 0)) == -1){
        perror("Error creating socket");
        exit(EXIT_FAILURE);
    }
    if(bind(sock, server_ptr, sizeof(server)) == -1){
        perror("Error binding socket");
        exit(EXIT_FAILURE);
    }
    if(listen(sock, buffer_size) == -1){ //Maybe change buffer_size 
        perror("Error listening on socket");
        exit(EXIT_FAILURE);
    }
    initialize(&buffer, buffer_size);
    while(config_index < config_length){
        char source[BUF_SIZE];
        char source_ip[INET_ADDRSTRLEN];
        char source_port[6];
        char target[BUF_SIZE];
        char target_ip[INET_ADDRSTRLEN];
        char target_port[6];
        int sockfd;
        int bytes_read = 0;
        char command[2048];
        read_config_line(source,source_ip,source_port,target,target_ip,target_port,config_buf,&config_index);
        if((sockfd = socket(AF_INET, SOCK_STREAM, 0)) == -1){
            perror("Error creating socket");
            exit(EXIT_FAILURE);
        }
        struct sockaddr_in serv_addr;
        struct sockaddr *serv_addr_ptr = (struct sockaddr*)&serv_addr;
        read_config_line(source,source_ip,source_port,target,target_ip,target_port,config_buf,&config_index);
        int port = htons(atoi(source_port));
        int port_target = htons(atoi(target_port));
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = port;
        serv_addr.sin_addr.s_addr = inet_addr(source_ip);
        if(connect(sockfd, serv_addr_ptr, sizeof(serv_addr)) == -1){
            perror("Error connecting to socket");
            exit(EXIT_FAILURE);
        }
        snprintf(command, sizeof(command), "LIST %s\n", source);  // Add \n
        if(safe_write(sockfd, command, strlen(command)) == -1){
            perror("Error writing to socket");
            exit(EXIT_FAILURE);
        }
        while((bytes_read += read(sockfd, buffer, BUF_SIZE)) > 0);
        if(bytes_read == -1){
            perror("Error reading from socket");
            exit(EXIT_FAILURE);
        }
        buffer[bytes_read] = '\0';
        int ind = 0;
        while(buffer[ind] != '.'){
            //Read all files
            while(buffer[ind] != '\n'){
                //Get the file name and insert it into the buffer and trigger condition variable if it is empty
            }
            ind++;
        }
        close(sockfd);
    }
    return 0;
}