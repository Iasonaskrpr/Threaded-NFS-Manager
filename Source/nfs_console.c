#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <time.h>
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
int valid_command(const char* command){
    char source[256];
    char target[256];
    char com[256];
    int parsed = sscanf(command, "%s %s %s",com, source, target);
    if (parsed < 1) return 0;

    if (strcmp(com, "shutdown") == 0) {
        return 1;
    }
    if (strcmp(com, "add") == 0) {
        return (parsed == 3); 
    }
    if (strcmp(com, "cancel") == 0) {
        return (parsed >= 2); 
    }
    return 0; 
}
void get_timestamp(char* time_str, int size) {
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    strftime(time_str, size, "%Y-%m-%d %H:%M:%S", t);
}
int main(int argc, char* argv[]){
    if(argc < 7){
        fprintf(stderr, "Usage: %s -l <console-logfile> -h <host_ip> -p <host_port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    char* logfile = NULL;
    char* host_ip = NULL;
    int host_port = 0;
    char command[1024];
    char time_str[20];
    char response[4096];
    char log_message[2000];
    int size;
    int bytes_read;
    for(int i = 1; i<argc;i+=2){
        if(!strcmp(argv[i],"-l")){
            logfile = argv[i+1];
        }
        else if(!strcmp(argv[i],"-h")){
            host_ip = argv[i+1];
        }
        else if(!strcmp(argv[i],"-p")){
            host_port = atoi(argv[i+1]);
        }
        else{
            fprintf(stderr, "Usage: %s -l <console-logfile> -h <host_ip> -p <host_port>\n", argv[0]);
        exit(EXIT_FAILURE);
        }
    }
    if(logfile == NULL || host_ip == NULL || host_port <= 0){
        fprintf(stderr, "Usage: %s -l <console-logfile> -h <host_ip> -p <host_port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    if(host_port < 1024 || host_port > 65535){
        fprintf(stderr, "Port number must be between 1024 and 65535\n");
        exit(EXIT_FAILURE);
    }
    int fd_log = open(logfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if(fd_log == -1){
        perror("Error opening log file");
        exit(EXIT_FAILURE);
    }
    struct sockaddr_in serv_addr;
    struct sockaddr *serv_addr_ptr = (struct sockaddr*)&serv_addr;
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if(sockfd == -1){
        perror("Error creating socket");
        exit(EXIT_FAILURE);
    }
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(host_port);
    serv_addr.sin_addr.s_addr = inet_addr(host_ip);
    if(connect(sockfd, serv_addr_ptr, sizeof(serv_addr)) == -1){
        perror("Error connecting to server");
        close(sockfd);
        exit(EXIT_FAILURE);
    }
    while(1){
        printf("> ");
        fflush(stdout);
        if((size = read(STDIN_FILENO,command,sizeof(command))) <= 0){
            perror("Error reading command");
            continue;
        }
        command[size] = '\0';
        if (command[size - 1] == '\n') {
            command[size - 1] = '\0';
        }
        if(!valid_command(command)){
            printf("Invalid Command\n");
            fflush(stdout);
            continue;
        }
        get_timestamp(time_str, sizeof(time_str));
        snprintf(log_message,sizeof(log_message),"[%s] Command %s\n",time_str,command);
        write(fd_log,log_message,strlen(log_message));
        size = strlen(command);
        if(write(sockfd,&size,sizeof(int))<0){
            perror("Error writing to server");
            continue;
        }
        if(write(sockfd, command, size) == -1){
            perror("Error writing to server");
            continue;
        }
        if(strncmp(command, "shutdown", 8) == 0){
            break;
        }
        if(read(sockfd,&size,sizeof(int))<0){
            perror("Error reading from server");
            continue;
        }
        if((bytes_read = read(sockfd, response, size)) <= 0){
            perror("Error reading from server");
            continue;
        }
        response[bytes_read] = '\0';
        printf("%s", response);
        fflush(stdout);
    }

    if(read(sockfd,&size,sizeof(int))<0){
        perror("Error reading from server");
    }
    if((bytes_read = read(sockfd, response, size)) < 0){
        perror("Error reading from server");
    }
    response[bytes_read] = '\0';
    printf("%s", response);
    fflush(stdout);
    close(sockfd);
    close(fd_log);
    return 0;
}