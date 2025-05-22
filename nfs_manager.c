#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <time.h>
#include "List.h"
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
//Reads a single line from the config file and keeps track of index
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
    int fd_config;
    int fd_log;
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

    fd_config = open(configfile, O_RDONLY);
    if(fd_config == -1){
        perror("Error opening config file");
        exit(EXIT_FAILURE);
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
    if(listen(sock, buffer_size) == -1){
        perror("Error listening on socket");
        exit(EXIT_FAILURE);
    }
    
    return 0;
}