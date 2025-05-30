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
#include <libgen.h>
void ensure_parent_dir(const char* path) {
    char tmp[1024];
    strncpy(tmp, path, sizeof(tmp));
    tmp[sizeof(tmp)-1] = '\0';
    char* dir = dirname(tmp);
    struct stat st = {0};
    if (stat(dir, &st) == -1) {
        mkdir(dir, 0777);
    }
}
void getdir(char* command, char* dir_name,int ind) {
    int i = 0;
    while (command[ind] != '\0' && command[ind] != '\n' && command[ind] != ' ') {
        dir_name[i++] = command[ind++];
    }
    dir_name[i] = '\0';
}
void get_chunk_size(const char* command, long* chunk_size, int ind) {
    char size_str[16];
    int i = 0, len = strlen(command);
    while (ind < len && command[ind] != ' ') {
        ind++;
    }
    if (ind < len) ind++;
    if (ind < len && (command[ind] == '-' || command[ind] == '+')) {
        if (i < (int)sizeof(size_str)-1) {
            size_str[i++] = command[ind++];
        }
    }
    while (ind < len && isdigit((unsigned char)command[ind]) && i < (int)sizeof(size_str)-1) {
        size_str[i++] = command[ind++];
    }
    size_str[i] = '\0';
    *chunk_size = atoi(size_str);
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
    int bts_to_read;
    int file_fd;
    int bytes_written = 0;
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
        long bts;
        bytes_read = read(client_sock, &bts_to_read, sizeof(int));
        if (bytes_read < 0) {
            perror("Error reading from client socket");
            close(client_sock);
            continue;
        }
        bytes_read = 0;
        while(bytes_read < bts_to_read){
            int r = read(client_sock, command + bytes_read, bts_to_read - bytes_read);
            if(r < 0){
                perror("Error reading from client socket");
                close(client_sock);
                continue;
            }
            bytes_read += r;
        }
        command[bytes_read] = '\0';
        if(strncmp(command, "LIST", 4) == 0){
            getdir(command, dir_name, 5); 
            if((source_dir = opendir(dir_name)) == NULL){
                snprintf(buf, sizeof(buf), "ERROR opening directory: %s\n", strerror(errno));
                write(client_sock, buf, strlen(buf) + 1);
                perror("Error opening directory");
                close(client_sock);
                continue; 
            }
            while((dir_entry = readdir(source_dir)) != NULL){
                if(dir_entry->d_name[0] == '.'){ // Skip hidden files
                    continue;
                }
                snprintf(buf, sizeof(buf), "%s\n", dir_entry->d_name);
                bts = strlen(buf);
                write(client_sock, buf, strlen(buf));
            }
            bts = 0;
            write(client_sock, ".", 1); // Indicate end of listing
            closedir(source_dir);
            close(client_sock);
        }
        else if(strncmp(command, "PULL", 4) == 0){
            struct stat file_stat;
            getdir(command, dir_name, 5);
            if(stat(dir_name, &file_stat) == -1){
                bts = -1;
                write(client_sock, &bts, sizeof(off_t));
                write(client_sock, strerror(errno), strlen(strerror(errno)) + 1);
                close(client_sock);
                continue; 
            }
            file_fd = open(dir_name, O_RDONLY);
            if(file_fd == -1){
                bts = -1;
                write(client_sock, &bts, sizeof(off_t));
                write(client_sock, strerror(errno), strlen(strerror(errno)) + 1);
                close(client_sock);
                continue; 
            }
            if (fstat(file_fd, &file_stat) == -1) {
                bts = -1;
                write(client_sock, &bts, sizeof(off_t));
                write(client_sock, strerror(errno), strlen(strerror(errno)) + 1);
                close(client_sock);
                continue;
            }
            if(write(client_sock, &file_stat.st_size, sizeof(file_stat.st_size)) == -1){
                perror("Error sending file size");
                close(file_fd);
                close(client_sock);
                continue;
            }
            bytes_read = 0;
            bytes_written = 0;
            bytes_read = read(file_fd, buf, sizeof(buf));
            while(bytes_written< file_stat.st_size){
                if(bytes_read == -1){
                    write(client_sock, strerror(errno), strlen(strerror(errno)) + 1);
                    close(file_fd);
                    close(client_sock);
                }
                bts = write(client_sock, buf, bytes_read);
                if(bts == -1){
                    perror("Error sending file data");
                    close(file_fd);
                    close(client_sock);
                    continue;
                }
                bytes_written += bts;
                if(bytes_written < file_stat.st_size){
                    bytes_read = read(file_fd, buf, sizeof(buf));
                    if(bytes_read == -1){
                        perror("Error reading from file");
                        write(client_sock, strerror(errno), strlen(strerror(errno)) + 1);
                        close(file_fd);
                        close(client_sock);
                        continue;
                    }
                }
            }
            close(file_fd);
            close(client_sock);
        }
        else if(strncmp(command, "PUSH", 4) == 0){
            int end = 0;
            while(!end){
                getdir(command, dir_name, 5);
                get_chunk_size(command, &bts,5);
                if(bts == 0){
                    end = 1;
                    write(client_sock, "." , 1);
                    close(client_sock);
                    continue; 
                }
                else if(bts == -1){
                    ensure_parent_dir(dir_name);
                    file_fd = open(dir_name, O_WRONLY | O_CREAT | O_TRUNC, 0777);
                    bts = 0;
                    if(file_fd == -1){
                        perror("Error creating file");
                        write(client_sock, strerror(errno), strlen(strerror(errno)) + 1);
                        continue; 
                    }
                    write(client_sock,&bts,sizeof(int));
                }
                else if(bts > 0){
                    file_fd = open(dir_name,O_WRONLY);
                    if(file_fd == -1){
                        perror("Error opening file for writing");
                        write(client_sock, strerror(errno), strlen(strerror(errno)) + 1);
                        close(client_sock);
                        continue; 
                    }
                    bytes_read = 0;
                    while(bytes_read < bts){
                        int r = read(client_sock, buf, bts - bytes_read);
                        if(r < 0){
                            perror("Error reading from client socket");
                            write(client_sock, strerror(errno), strlen(strerror(errno)) + 1);
                            close(file_fd);
                            close(client_sock);
                            continue;
                        }
                        if(write(file_fd, buf, r) == -1){
                            perror("Error writing to file");
                            bts = -1;
                            write(client_sock,&bts,sizeof(int));
                            write(client_sock, strerror(errno), strlen(strerror(errno)) + 1);
                            close(file_fd);
                            close(client_sock);
                            continue;
                        }
                        bytes_read += r;
                    }
                    bts = 0;
                    write(client_sock,&bts,sizeof(int));  
            }
            else{
                bts = -1;
                write(client_sock,&bts,sizeof(int));
                write(client_sock, "Invalid chunk size\n", 20);
                close(client_sock);
                continue;
            }
            bytes_read = read(client_sock, &bts_to_read, sizeof(int));
            if (bytes_read < 0) {
                perror("Error reading from client socket");
                close(client_sock);
                continue;
            }
            bytes_read = 0;
            while(bytes_read < bts_to_read){
                int r = read(client_sock, command + bytes_read, bts_to_read - bytes_read);
                if(r < 0){
                    perror("Error reading from client socket");
                    close(client_sock);
                    continue;
                    }
                    bytes_read += r;
                }
                command[bytes_read] = '\0';
            bts_to_read = 0;
        }
}
    else{
        write(client_sock, "Unknown command\n", 17);
        }
    }
}