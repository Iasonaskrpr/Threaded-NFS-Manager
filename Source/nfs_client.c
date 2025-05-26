#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/types.h>
#include <time.h>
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
#include <dirent.h>
#include <ctype.h>
void getdir(char* command, char* dir_name,int ind) {
    int i = 0;
    while (command[ind] != '\0' && command[ind] != '\n') {
        if (command[ind] == ' ') {
            ind++;
            continue;
        }
        dir_name[i++] = command[ind++];
    }
    dir_name[i] = '\0';
}

int main(int argc, char *argv[]){
    if(argc != 3){
        fprintf(stderr, "Usage: %s -p <server_port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    int server_port = atoi(argv[2]);
    if(server_port < 1024 || server_port > 65535){
        fprintf(stderr, "Port number must be between 1024 and 65535\n");
        exit(EXIT_FAILURE);
    }
    struct sockaddr_in server_addr;
    struct sockaddr *server_addr_ptr = (struct sockaddr*)&server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(server_port);
    struct dirent *dir_entry;
    server_addr.sin_addr.s_addr = INADDR_ANY; 
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    DIR* source_dir;
    char command[2048];
    char buf[65536];
    char dir_name[2048];
    if(sockfd == -1){
        perror("Error creating socket");
        exit(EXIT_FAILURE);
    }
    if(bind(sockfd, server_addr_ptr, sizeof(server_addr)) == -1){
        perror("Error binding socket");
        close(sockfd);
        exit(EXIT_FAILURE);
    }
    if(listen(sockfd, 20) == -1){
        perror("Error listening on socket");
        close(sockfd);
        exit(EXIT_FAILURE);
    }
    while(1){
        int client_sock = accept(sockfd, NULL, NULL);
        if(client_sock == -1){
            perror("Error accepting connection");
            continue;
        }
        
        int bytes_read = 0;
        int bts;
        if((bytes_read = read(client_sock, command, sizeof(command) - 1)) <= 0){
            perror("Error reading from client socket");
            close(client_sock);
            continue;
        }
        command[bytes_read] = '\0';
        if(strncmp(command, "LIST", 4) == 0){
            getdir(command, dir_name, 5); 
            if((source_dir = opendir(dir_name)) == NULL){
                bts = -1;
                write(client_sock, &bts, sizeof(int));
                write(client_sock, strerror(errno), strlen(strerror(errno)) + 1);
                close(client_sock);
                continue; 
            }
            while((dir_entry = readdir(source_dir)) != NULL){
                if(dir_entry->d_name[0] == '.'){ // Skip hidden files
                    continue;
                }
                snprintf(buf, sizeof(buf), "%s\n", dir_entry->d_name);
                write(client_sock, buf, strlen(buf));
            }
            write(client_sock, ".", 1); // Indicate end of listing
            closedir(source_dir);
            close(client_sock);
        }
        else if(strncmp(command, "PULL", 4) == 0){
            
        }
        else if(strncmp(command, "PUSH", 4) == 0){
            // Handle PUSH command
        }
        else{
            bts = -1;
            write(client_sock,&bts,sizeof(int));
            write(client_sock, "Unknown command\n", 17);
        }
    }
}