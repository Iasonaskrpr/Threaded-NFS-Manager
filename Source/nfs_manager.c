#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <time.h>
#include "../Data_Structs/Queue.h"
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
#include <sys/syscall.h>

#define BUF_SIZE 65536
queue* buffer = NULL; 
int fd_log; // File descriptor for the log file
//Reads a single line from the config file and keeps track of index
pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
void get_timestamp(char* time_str, int size) {
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    strftime(time_str, size, "%Y-%m-%d %H:%M:%S", t);
}

int get_source_and_target(char* command, char* source, char* source_ip, char* source_port,char* target, char* target_ip, char* target_port) {
    int ind = 4; //Start after cancel
    int i = 0;
    while (command[ind] != '@') {
        if (command[ind] == '\0') {
            return -1; // Error: unexpected end of command
        }
        source[i++] = command[ind++];
    }
    source[i] = '\0';
    ind++;
    i = 0;
    while (command[ind] != ':') {
        if (command[ind] == '\0') {
            return -1; // Error: unexpected end of command
        }
        source_ip[i++] = command[ind++];
    }
    source_ip[i] = '\0';
    ind++;
    i = 0;
    while (command[ind] != ' ') {
        if (command[ind] == '\0') {
            return -1; // Error: unexpected end of command
        }
        if (!isdigit(command[ind])) {
            return -1; // Error: invalid port number
        }
        source_port[i++] = command[ind++];
    }
    source_port[i] = '\0';
    ind++;
    i = 0;
    while (command[ind] != '@') {
        if (command[ind] == '\0') {
            return -1; // Error: unexpected end of command
        }
        target[i++] = command[ind++];
    }
    target[i] = '\0';
    ind++;
    i = 0;  
    while (command[ind] != ':') {
        if (command[ind] == '\0') {
            return -1; // Error: unexpected end of command
        }
        target_ip[i++] = command[ind++];
    }
    target_ip[i] = '\0';
    ind++;
    i = 0;
    while (command[ind] != '\0' && command[ind] != '\n') {
        if (!isdigit(command[ind])) {
            return -1; // Error: invalid port number
        }
        target_port[i++] = command[ind++];
    }
    target_port[i] = '\0';
    if (command[ind] != '\0' && command[ind] != '\n') {
        return -1; // Error: unexpected character after port number
    }
    if (i == 0) {
        return -1; // Error: port number cannot be empty
    }
    if (command[ind] == '\n') {
        command[ind] = '\0'; // Null-terminate the command if it ends with a newline
    }
    return 0;
}
int get_source(char* command, char* source, char* source_ip, char* source_port) {
    int ind = 7; //Start after cancel
    int i = 0;
    while (command[ind] != '@') {
        if (command[ind] == '\0') {
            return -1; // Error: unexpected end of command
        }
        source[i++] = command[ind++];
    }
    source[i] = '\0';
    ind++;
    i = 0;
    while (command[ind] != ':') {
        if (command[ind] == '\0') {
            return -1; // Error: unexpected end of command
        }
        source_ip[i++] = command[ind++];
    }
    source_ip[i] = '\0';
    ind++;
    i = 0;
    while (command[ind] != ' ') {
        if (command[ind] == '\0') {
            return -1; // Error: unexpected end of command
        }
        if (!isdigit(command[ind])) {
            return -1; // Error: invalid port number
        }
        source_port[i++] = command[ind++];
    }
    source_port[i] = '\0';
    return 0;
}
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
int safe_read(int fd, void *buf, int count) {
    int bytes_read = 0;
    int ret;
    while (bytes_read < count) {
        ret = read(fd, (char *)buf + bytes_read, count - bytes_read);
        if (ret < 0) {
            if (errno == EINTR) {
                continue; 
            }
            return -1;
        } else if (ret == 0) {
            break;
        }
        bytes_read += ret;
    }
    return bytes_read;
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
    while(1){
        char source[1024];
        char source_ip[1024];
        int source_port;
        int target_port;
        char target[1024];
        char log_buf[BUF_SIZE];
        int net_len;
        char target_ip[1024];
        int bytes_to_read,bytes_read;
        int sockfd,sockfd_target;
        char command[4096];
        char buf[BUF_SIZE];
        char time_str[20];
        char filename[1024];
        char full_source[2048];
        char full_target[2048];
        char response[1024];
        int wrt;
        struct sockaddr_in serv_addr,serv_addr_target;
        struct sockaddr *serv_addr_target_ptr = (struct sockaddr*)&serv_addr_target;
        struct sockaddr *serv_addr_ptr = (struct sockaddr*)&serv_addr;
        if(pop(&buffer, source, target, source_ip, target_ip, &source_port, &target_port, filename) == -1){
            pthread_exit(NULL);
        }
        snprintf(full_source, sizeof(full_source), "%s/%s", source, filename);
        snprintf(full_target, sizeof(full_target), "%s/%s", target, filename);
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
        serv_addr_target.sin_family = AF_INET;
        serv_addr_target.sin_port = htons(target_port);
        serv_addr_target.sin_addr.s_addr = inet_addr(target_ip);
        if((sockfd_target = socket(AF_INET, SOCK_STREAM, 0)) == -1){
            perror("Error creating target socket");
            close(sockfd);
            exit(EXIT_FAILURE);
        }
        if(connect(sockfd_target, serv_addr_target_ptr, sizeof(serv_addr_target)) == -1){
            perror("Error connecting to target socket");
            close(sockfd);
            close(sockfd_target);
            exit(EXIT_FAILURE);
        }
        snprintf(command, sizeof(command), "PULL %s\n", full_source);
        wrt = strlen(command);
        safe_write(sockfd, &wrt, sizeof(int));
        safe_write(sockfd, command, strlen(command));
        if(safe_read(sockfd, &net_len, sizeof(off_t)) == -1){
            close(sockfd);
            close(sockfd_target);
            perror("Error reading from socket");
            get_timestamp(time_str, sizeof(time_str));
            snprintf(log_buf, sizeof(log_buf), "[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PULL] [ERROR] [Failed to read length: %s]\n", time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), strerror(errno));
            pthread_mutex_lock(&log_mutex);
            safe_write(fd_log, log_buf, strlen(log_buf));
            pthread_mutex_unlock(&log_mutex);
            continue;
        }
        get_timestamp(time_str, sizeof(time_str));
        bytes_to_read = net_len;
        if(bytes_to_read < 0){
            // Read the rest of the data, it is the error message
            char error_message[4096];
            bytes_read = safe_read(sockfd, error_message, 4095);
            error_message[bytes_read] = '\0';
            get_timestamp(time_str, sizeof(time_str));
            snprintf(log_buf, sizeof(log_buf), "[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PULL] [ERROR] [%s]\n", time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid) , error_message);
            pthread_mutex_lock(&log_mutex);
            safe_write(fd_log, log_buf, strlen(log_buf));
            pthread_mutex_unlock(&log_mutex);
            close(sockfd);
            close(sockfd_target);
            continue;
        }
        bytes_read = 0;
        int error = 0;
        snprintf(command, sizeof(command), "PUSH %s -1\n", full_target);
        wrt = strlen(command);
        if (safe_write(sockfd_target, &wrt, sizeof(int)) == -1||safe_write(sockfd_target, command,wrt) == -1) {
            get_timestamp(time_str, sizeof(time_str));
            snprintf(log_buf, sizeof(log_buf),"[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PUSH] [ERROR] [Failed to write to target: %s]\n",time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), strerror(errno));
            pthread_mutex_lock(&log_mutex);
            safe_write(fd_log, log_buf, strlen(log_buf));
            pthread_mutex_unlock(&log_mutex);
            continue;
        }
        if(safe_read(sockfd_target,&wrt,sizeof(int)) <0){
            get_timestamp(time_str, sizeof(time_str));
            snprintf(log_buf, sizeof(log_buf),"[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PUSH] [ERROR] [Failed to write to target: %s]\n",time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), strerror(errno));
            pthread_mutex_lock(&log_mutex);
            safe_write(fd_log, log_buf, strlen(log_buf));
            pthread_mutex_unlock(&log_mutex);
            continue;
        }
        if(wrt == -1){
            bytes_read = safe_read(sockfd,buf,sizeof(buf));
            buf[bytes_read] = '\0';
            get_timestamp(time_str, sizeof(time_str));
            snprintf(log_buf, sizeof(log_buf),"[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PUSH] [ERROR] [%s]\n",time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), strerror(errno));
            pthread_mutex_lock(&log_mutex);
            safe_write(fd_log, log_buf, strlen(log_buf));
            pthread_mutex_unlock(&log_mutex);
            close(sockfd_target);
            close(sockfd);
            continue;
        }
        while (bytes_read < bytes_to_read) {
            int chunk_size = (bytes_to_read - bytes_read > BUF_SIZE) ? BUF_SIZE : (bytes_to_read - bytes_read);
            int r = safe_read(sockfd, buf, chunk_size);
            if (r < 0) {
                error = 1; 
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf),"[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PULL] [ERROR] [Failed to read data chunk: %s]\n",time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), strerror(errno));
                pthread_mutex_lock(&log_mutex);
                safe_write(fd_log, log_buf, strlen(log_buf));
                pthread_mutex_unlock(&log_mutex);
                break;
            }
            snprintf(command, sizeof(command), "PUSH %s %d ", full_target, r);
            wrt = strlen(command);
            if (safe_write(sockfd_target, &wrt, sizeof(int)) == -1 || safe_write(sockfd_target, command, wrt) == -1 || safe_write(sockfd_target, buf, r) == -1) {
                error = 1;
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf),"[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PUSH] [ERROR] [Failed to write data chunk: %s]\n",time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), strerror(errno));
                pthread_mutex_lock(&log_mutex);
                safe_write(fd_log, log_buf, strlen(log_buf));
                pthread_mutex_unlock(&log_mutex);
                break;
            }
            bytes_read += r;
            if(safe_read(sockfd_target,&wrt,sizeof(int)) <0){
                error = 1;
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf),"[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PUSH] [ERROR] [%s]\n",time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), strerror(errno));
                pthread_mutex_lock(&log_mutex);
                safe_write(fd_log, log_buf, strlen(log_buf));
                pthread_mutex_unlock(&log_mutex);
                break;
            }
            if(wrt == -1){
                error = 1;
                bytes_read = safe_read(sockfd,buf,sizeof(buf));
                buf[bytes_read] = '\0';
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf),"[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PUSH] [ERROR] [%s]\n",time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), strerror(errno));
                pthread_mutex_lock(&log_mutex);
                safe_write(fd_log, log_buf, strlen(log_buf));
                pthread_mutex_unlock(&log_mutex);
                close(sockfd_target);
                close(sockfd);
                break;
            }
        }
        if (error) {
            close(sockfd);
            close(sockfd_target);
            continue; // Skip logging if there was an error
        }
        snprintf(command, sizeof(command), "PUSH %s 0 ", full_target);
        wrt = strlen(command);
        if (safe_write(sockfd_target, &wrt, sizeof(int)) == -1 || safe_write(sockfd_target, command, strlen(command)) == -1){
            close(sockfd);
            close(sockfd_target);
            perror("Error writing to target socket");
            get_timestamp(time_str, sizeof(time_str));
            snprintf(log_buf, sizeof(log_buf), "[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PUSH] [ERROR] [Failed to signal end of push: %s]\n", time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), strerror(errno));
            pthread_mutex_lock(&log_mutex);
            safe_write(fd_log, log_buf, strlen(log_buf));
            pthread_mutex_unlock(&log_mutex);
            continue;
        }
        
        // Since reading and writting are simoltaneous, we can log both operations here
        bytes_read = safe_read(sockfd_target, response, sizeof(response));
        response[bytes_read] = '\0';
        if(response[0] != '.') {
            get_timestamp(time_str, sizeof(time_str));
            snprintf(log_buf, sizeof(log_buf), "[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PUSH] [ERROR] [%s]\n", time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid),response);
            pthread_mutex_lock(&log_mutex);
            safe_write(fd_log, log_buf, strlen(log_buf));
            pthread_mutex_unlock(&log_mutex);
            close(sockfd);
            close(sockfd_target);
            continue;
        }
        snprintf(log_buf, sizeof(log_buf), "[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PULL] [SUCCESS] [%d bytes pulled]\n", time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), bytes_to_read);
        pthread_mutex_lock(&log_mutex);
        safe_write(fd_log, log_buf, strlen(log_buf));
        pthread_mutex_unlock(&log_mutex);
        get_timestamp(time_str, sizeof(time_str));
        snprintf(log_buf, sizeof(log_buf), "[%s] [%s@%s:%d] [%s@%s:%d] [%ld] [PUSH] [SUCCESS] [%d bytes pushed]\n", time_str, full_source, source_ip, source_port, full_target, target_ip, target_port, syscall(SYS_gettid), bytes_to_read);
        pthread_mutex_lock(&log_mutex);
        safe_write(fd_log, log_buf, strlen(log_buf));
        pthread_mutex_unlock(&log_mutex);
        close(sockfd);
        close(sockfd_target);
    }
    return NULL;
}
int main(int argc, char* argv[]){
    char time_str[20]; //Used to store time
    int socket_number,sock;       
    char command[4096];
    int sz;
    struct sockaddr_in server,client;
    struct sockaddr *server_ptr = (struct sockaddr*)&server;
    struct sockaddr *client_ptr = (struct sockaddr*)&client;
    struct sockaddr_in serv_addr;
    struct sockaddr *serv_addr_ptr = (struct sockaddr*)&serv_addr;
    socklen_t client_len = sizeof(client);
    int thread_limit = 0;
    char *logfile = NULL; //Used to store logfile
    char *configfile = NULL; //Used to store configfile
    int buffer_size = 0;
    char config_buf[BUF_SIZE]; //Will be used to read config file
    char log_buf[BUF_SIZE]; 
    int fd_config;
    int config_length = 0;
    int config_index = 0;
    int port;
    int read_bytes;
    char source[2048];
    char source_ip[INET_ADDRSTRLEN];
    char source_port[6];
    char target[2048];
    char target_ip[INET_ADDRSTRLEN];
    char buf[BUF_SIZE];
    char target_port[6];
    int sockfd;
    int bytes_read = 0;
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
    if(thread_handles == NULL){
        perror("Error allocating memory for thread handles");
        exit(EXIT_FAILURE);
    }
    if(pthread_mutex_init(&log_mutex, NULL) != 0){
        perror("Error initializing mutex");
        exit(EXIT_FAILURE);
    }
    fd_config = open(configfile, O_RDONLY);
    if(fd_config == -1){
        perror("Error opening config file");
        exit(EXIT_FAILURE);
    }
    while((read_bytes = safe_read(fd_config,config_buf,BUF_SIZE)) > 0){
        config_length += read_bytes;
    }
    if(read_bytes == -1){
        perror("Error reading config file");
        exit(EXIT_FAILURE);
        }
    fd_log = open(logfile, O_RDWR | O_CREAT|O_TRUNC, 0644);
    if(fd_log == -1){
        perror("Error opening log file");
        exit(EXIT_FAILURE);
    }
    signal(SIGPIPE, SIG_IGN); //Make sure program doesn't get killed if a socket is broken
    //Set up socket to communicate with console
    server.sin_family = AF_INET;
    server.sin_port = htons(socket_number);
    server.sin_addr.s_addr = htonl(INADDR_ANY);
    if((sock = socket(AF_INET, SOCK_STREAM, 0)) == -1){
        perror("Error creating socket");
        exit(EXIT_FAILURE);
    }
    if(bind(sock, server_ptr, sizeof(server)) == -1){
        close(sock);
        perror("Error binding socket");
        exit(EXIT_FAILURE);
    }
    if(listen(sock, buffer_size) == -1){// Maybe change size
        close(sock);
        perror("Error listening on socket");
        exit(EXIT_FAILURE);
    }
    initialize(&buffer, buffer_size);
    for(int i = 0; i < thread_limit; i++){
        pthread_create(&thread_handles[i], NULL, worker, NULL);
    }
    while(config_index < config_length){
        read_config_line(source,target,source_ip,source_port,target_ip,target_port,config_buf,&config_index);
        if((sockfd = socket(AF_INET, SOCK_STREAM, 0)) == -1){
            perror("Error creating socket");
            exit(EXIT_FAILURE);
        }
        struct sockaddr_in serv_addr;
        struct sockaddr *serv_addr_ptr = (struct sockaddr*)&serv_addr;
        int port = atoi(source_port);
        int port_target = atoi(target_port);
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(port);
        serv_addr.sin_addr.s_addr = inet_addr(source_ip);
        if(connect(sockfd, serv_addr_ptr, sizeof(serv_addr)) == -1){
            perror("Error connecting to socket");
            exit(EXIT_FAILURE);
        }
        snprintf(command, sizeof(command), "LIST %s\n", source);  
        int wrt = strlen(command);
        if(safe_write(sockfd, &wrt, sizeof(int)) == -1 || safe_write(sockfd, command, strlen(command)) == -1){
            perror("Error writing to socket");
            exit(EXIT_FAILURE);
        }
        int ind = 0;
        int done = 0;
        while (!done) {
            if (buf[ind] == '\0' || ind >= bytes_read) {
                bytes_read = safe_read(sockfd, buf, BUF_SIZE - 1);
                if (bytes_read < 0) {
                    perror("Error reading from socket");
                    close(sockfd);
                    exit(EXIT_FAILURE);
                }
                buf[bytes_read] = '\0';
                if(buf[0] == 'E'&& buf[1] == 'R'&& buf[2] == 'R'&& buf[3] == 'O' && buf[4] == 'R') {
                    printf("Error listing %s %s\n", source,buf + 5); //Maybe log?
                    ind = bytes_read; // Move to the end of the buffer
                    continue;
                }
                if (bytes_read == 0) {
                    break;
                }
                buf[bytes_read] = '\0';
                ind = 0;
            }
            if (buf[ind] == '.') {
                if (buf[ind + 1] == '\n' || buf[ind + 1] == '\0') {
                    done = 1;
                    break;
                }
            }
            char filename[2048];
            int i = 0;
            while (buf[ind] != '\n' && buf[ind] != '\0' && i < (int)(sizeof(filename) - 1) && ind < bytes_read) {
                filename[i++] = buf[ind++];
            }
            filename[i] = '\0';
            if (buf[ind] == '\n') {
                ind++;
            }
            if (i > 0) {
                push(&buffer, source, target, source_ip, target_ip, port, port_target, filename);
            }
        }
        close(sockfd);
    }
    close(fd_config);
    int client_sock;
    client_sock = accept(sock, client_ptr, &client_len);
    while(1) {
        if(client_sock < 0) {
            perror("Error accepting connection");
            exit(EXIT_FAILURE);
        }
        if(safe_read(client_sock,&bytes_read,sizeof(int))<0){
            perror("Error reading from client socket");
            exit(EXIT_FAILURE); 
        }

        if(safe_read(client_sock,command,bytes_read)<0){
            perror("Error reading from client socket");
            exit(EXIT_FAILURE);
        }
        command[bytes_read] = '\0'; 
        if(strncmp(command, "shutdown", 8) == 0) {
            get_timestamp(time_str, sizeof(time_str));
            printf("[%s] Shutting down manager...\n", time_str);
            break;// Exit the loop to start shutdown sequence
        }
        else if(strncmp(command, "add", 3) == 0) {
            if(get_source_and_target(command, source, source_ip, source_port, target, target_ip, target_port) == -1) {
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf), "[%s] Invalid add command\n", time_str);
                sz = strlen(log_buf);
                safe_write(client_sock,&sz,sizeof(int));
                safe_write(client_sock, log_buf, sz);
                printf("%s", log_buf);
                continue;
            }
            if(is_syncing(buffer, source, target ,atoi(source_port), source_ip)) {
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf), "[%s] Already in queue: %s@%s:%s\n", time_str, source, source_ip, source_port);
                sz = strlen(log_buf);
                safe_write(client_sock,&sz,sizeof(int));
                safe_write(client_sock, log_buf, sz);
                printf("%s", log_buf);
                continue;
            }
            port = htons(atoi(source_port));
            serv_addr.sin_family = AF_INET;
            serv_addr.sin_port = port;
            serv_addr.sin_addr.s_addr = inet_addr(source_ip);
            sockfd = socket(AF_INET, SOCK_STREAM, 0);
            if(connect(sockfd, serv_addr_ptr, sizeof(serv_addr)) == -1){
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf), "[%s] Error connecting to socket: %s@%s:%s\n", time_str, source, source_ip, source_port);
                sz = strlen(log_buf);
                safe_write(client_sock,&sz,sizeof(int));
                safe_write(client_sock, log_buf, sz);
                continue;
            }
            snprintf(command, sizeof(command), "LIST %s\n", source);  // Add \n
            int wrt = strlen(command);
            if(safe_write(sockfd, &wrt, sizeof(int)) == -1 || safe_write(sockfd, command, strlen(command)) == -1){
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf), "[%s] Error writing to socket: %s@%s:%s\n", time_str, source, source_ip, source_port);
                sz = strlen(log_buf);
                safe_write(client_sock,&sz,sizeof(int));
                safe_write(client_sock, log_buf, sz);
                printf("%s", log_buf);
                continue;
            }
            if((bytes_read = safe_read(sockfd, buf, BUF_SIZE)) == -1){
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf), "[%s] Error reading from socket: %s@%s:%s\n", time_str, source, source_ip, source_port);
                sz = strlen(log_buf);
                safe_write(client_sock,&sz,sizeof(int));
                safe_write(client_sock, log_buf, sz);
                printf("%s", log_buf);
                continue;
            }
            buf[bytes_read] = '\0';
            int ind = 0;
            int done = 0;
            while (!done) {
                if (buf[ind] == '\0' || ind >= bytes_read) {
                    bytes_read = safe_read(sockfd, buf, BUF_SIZE - 1);
                    if (bytes_read < 0) {
                        get_timestamp(time_str, sizeof(time_str));
                        snprintf(log_buf, sizeof(log_buf), "[%s] Error reading from socket: %s@%s:%s\n", time_str, source, source_ip, source_port);
                        sz = strlen(log_buf);
                        safe_write(client_sock,&sz,sizeof(int));
                        safe_write(client_sock, log_buf, sz);
                        printf("%s", log_buf);
                        done = 1;
                        continue;
                    }
                    if (bytes_read == 0) {
                        break;
                        }
                    buf[bytes_read] = '\0';
                    ind = 0;
                    }
                if (buf[ind] == '.') {
                    if (buf[ind + 1] == '\n' || buf[ind + 1] == '\0') {
                        done = 1;
                        break;
                    }
                }
                char filename[2048];
                int i = 0;
                while (buf[ind] != '\n' && buf[ind] != '\0' && i < (int)(sizeof(filename) - 1) && ind < bytes_read) {
                    filename[i++] = buf[ind++];
                }
                filename[i] = '\0';
                if (buf[ind] == '\n') {
                    ind++;
                }
                if (i > 0) {
                    push(&buffer, source, target, source_ip, target_ip, atoi(source_port), atoi(target_port), filename);
                }
                }
                close(sockfd);
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf), "[%s] Added file: %s@%s:%d -> %s@%s:%d\n", time_str, source, source_ip, atoi(source_port), target, target_ip, atoi(target_port));
                pthread_mutex_lock(&log_mutex);
                safe_write(fd_log, log_buf, strlen(log_buf));
                pthread_mutex_unlock(&log_mutex);
                sz = strlen(log_buf);
                safe_write(client_sock,&sz,sizeof(int));
                safe_write(client_sock, log_buf, sz);
                printf("%s", log_buf);
            }
        else if(strncmp(command, "cancel", 6) == 0) {
            if(get_source(command, source, source_ip, source_port) == -1) {
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf), "[%s] Invalid cancel command\n", time_str);
                sz = strlen(log_buf);
                safe_write(client_sock,&sz,sizeof(int));
                safe_write(client_sock, log_buf, sz);
                printf("%s", log_buf);
                continue;
            }
            if(!is_syncing(buffer, source, target ,atoi(source_port), source_ip)) {
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf), "[%s] Directory not being synchronized: %s@%s:%s\n", time_str, source, source_ip, source_port);
                sz = strlen(log_buf);
                safe_write(client_sock,&sz,sizeof(int));
                safe_write(client_sock, log_buf, sz);
                printf("%s", log_buf);
                continue;
            }
            else {
                remove_all_syncing(&buffer, source, target, atoi(source_port), source_ip);
                get_timestamp(time_str, sizeof(time_str));
                snprintf(log_buf, sizeof(log_buf), "[%s] Synchronization stopped: %s@%s:%s\n", time_str, source, source_ip, source_port);
                sz = strlen(log_buf);
                safe_write(client_sock,&sz,sizeof(int));
                safe_write(client_sock, log_buf, sz);
                pthread_mutex_lock(&log_mutex);
                safe_write(fd_log, log_buf, strlen(log_buf));
                pthread_mutex_unlock(&log_mutex);
                printf("%s", log_buf);
            }
        }
        else {
            fprintf(stderr, "Unknown command: %s\n", command);
            snprintf(log_buf, sizeof(log_buf), "Unknown command: %s\n", command);
            sz = strlen(log_buf);
            safe_write(client_sock,&sz,sizeof(int));
            safe_write(client_sock, log_buf, sz);
        }
    }
    for (int i = 0; i < thread_limit; i++) {
        push(&buffer, "", "", "", "", -1, -1,""); // Push a special shutdown message
    }
    get_timestamp(time_str,sizeof(time_str));
    printf("[%s] Waiting for all active workers to finish.\n",time_str);
    get_timestamp(time_str, sizeof(time_str));
    printf("[%s] Processing remaining queued tasks.\n",time_str);
    for (int i = 0; i < thread_limit; i++) {
        pthread_join(thread_handles[i], NULL); // Wait for all threads to finish
    }
    get_timestamp(time_str, sizeof(time_str));
    snprintf(log_buf,sizeof(log_buf),"[%s] Manager shutdown complete exiting now.\n", time_str);
    read_bytes = strlen(log_buf);
    safe_write(client_sock,&read_bytes,sizeof(int));
    safe_write(client_sock, log_buf, read_bytes); 
    printf("%s",log_buf);
    close(fd_config);
    close(fd_log);
    destroy(buffer); // Clean up the queue
    free(thread_handles); // Free the thread handles array
    close(client_sock);
    close(sock); // Close the server socket
    return 0;
}