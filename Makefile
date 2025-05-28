CC = gcc
CFLAGS = -g -Wall
COMPILE_ONLY = -c $(CFLAGS)

SRC_DIR = Source
DATA_DIR = Data_Structs

OBJ_DIR = ObjectFiles
LOG_DIR = LogFiles
BACKUP_DIR = backup

MANAGER_OBJS = $(OBJ_DIR)/nfs_manager.o $(OBJ_DIR)/Queue.o
CONSOLE_OBJS = $(OBJ_DIR)/nfs_console.o

MANAGER_EXEC = nfs_manager
CONSOLE_EXEC = nfs_console
CLIENT_EXEC = nfs_client

# Default target
all: dirs $(MANAGER_EXEC) $(CONSOLE_EXEC) $(CLIENT_EXEC)

# Create required directories
dirs:
	mkdir -p $(OBJ_DIR) $(LOG_DIR) $(BACKUP_DIR)

# Build executables
$(MANAGER_EXEC): $(MANAGER_OBJS)
	$(CC) $(CFLAGS) $^ -o $@

$(CONSOLE_EXEC): $(CONSOLE_OBJS)
	$(CC) $(CFLAGS) $^ -o $@

$(CLIENT_EXEC): $(SRC_DIR)/nfs_client.c
	$(CC) $(CFLAGS) $< -o $@

# Object files
$(OBJ_DIR)/nfs_manager.o: $(SRC_DIR)/nfs_manager.c
	$(CC) $(COMPILE_ONLY) $< -o $@

$(OBJ_DIR)/nfs_console.o: $(SRC_DIR)/nfs_console.c
	$(CC) $(COMPILE_ONLY) $< -o $@

$(OBJ_DIR)/Queue.o: $(DATA_DIR)/Queue.c
	$(CC) $(COMPILE_ONLY) $< -o $@

# Individual build targets
manager: dirs $(MANAGER_EXEC)
console: dirs $(CONSOLE_EXEC)
client: dirs $(CLIENT_EXEC)

# Clean everything
clean:
	rm -f $(OBJ_DIR)/*.o $(MANAGER_EXEC) $(CONSOLE_EXEC) $(CLIENT_EXEC) fss_out fss_in
	rm -rf $(OBJ_DIR)

# Run combinations
run: all
	./$(MANAGER_EXEC) -l $(LOG_DIR)/logfile.txt -c ConfigFiles/config.txt -n 15 &
	./$(CONSOLE_EXEC) -l $(LOG_DIR)/consolelogfile.txt

run_manager: manager
	./$(MANAGER_EXEC) -l $(LOG_DIR)/logfile.txt -c ConfigFiles/config.txt -n 15

run_console: console
	./$(CONSOLE_EXEC) -l $(LOG_DIR)/consolelogfile.txt

run_client: client
	./$(CLIENT_EXEC)

.PHONY: all clean run dirs manager console client run_manager run_console run_client
