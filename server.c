#include<stdio.h>
#include<stdlib.h>
#include<string.h> //memset()
#include<unistd.h> //close
#include<sys/socket.h> //socket(), setsocketopt(), bind()
#include<netinet/in.h> //struct sockaddr_in, htons(), htonl(), INADDR_ANY

//headers for accepting the port number from command line
#include<errno.h> //errno and ERANGE
//--------------------------

//helper function signatures
static void handle_client(int clientfd);
static int parse_request(char* , char* , char* , char*);
static int resolve_safe_path(const char* , char* , size_t );
//----------------------------

int main(int argc, char *argv[]){
    //Cleanly verifying and accepting command line values
    if(argc != 2){
        fprintf(stderr, "Usage: %s <portnumber>\n", argv[0]);
        return 1;
    }
    char *end = NULL;
    errno = 0;
    long port = strtol(argv[1],&end,10);
    if(errno || *end != '\0' || end == argv[1] || port > 65535 || port < 1){
        return fprintf(stderr, "Invalid Port Number %s\n", argv[1]), 1;
    }
    printf("Port chosen: %d\n", (int)port);
    errno = 0;
    //--------------------------------------------------
    //2. Socket creation
    int opt = 1;
    int sockfd = socket(PF_INET, SOCK_STREAM, 0);
    if(sockfd == -1){
        perror("Socket");
        //close(sockfd);-> not needed since sockfd = -1. The kernel never created an FD
        return 1;
    }
    //errno = 0;
    if(setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1){
        perror("setsockopt");
        close(sockfd);
        return 1;
    }
    //errno = 0;
    struct sockaddr_in serveraddr;
    memset(&serveraddr, 0, sizeof(serveraddr));
    serveraddr.sin_family = AF_INET;
    serveraddr.sin_port = htons((uint16_t)port);
    serveraddr.sin_addr.s_addr = htonl(INADDR_ANY); //why are we using 0.0.0.0 as our IP address
    if(bind(sockfd, (struct sockaddr*)&serveraddr, sizeof(serveraddr)) == -1){
        perror("bind");
        close(sockfd);
        return 1;
    }
    printf("Successfully bound to port %d (FD %d)\n", (int)port, sockfd);
    //-------------------------------------------------
    //listening begins
    if(listen(sockfd, SOMAXCONN) == -1){
        perror("Listen");
        close(sockfd);
        return 1;
    }
    printf("Listening on port %d.\n", (int)port);
    int clientfd;
    while(1){
        clientfd = accept(sockfd, NULL, NULL);
        if(clientfd == -1){
            perror("Accept");
            continue;
        }
        printf("Client connected! (client_fd = %d)\n", clientfd);
        handle_client(clientfd);
        close(clientfd);
    }    
    //-------------------------------------------------
    close(sockfd);
    return 0;
}

static void handle_client(int clientfd){
    char buffer[1024], method[16], path[256], version[16], filepath[512];
    const char *response = "HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: 47\r\n\r\n<html><body><h1>Hello World!</h1></body></html>";
    ssize_t n = read(clientfd, buffer, sizeof(buffer)-1);
    if(n < 0) {
        perror("read");
        return;
    }
    else if(n == 0){
        printf("Client disconnected.\n");
        return;
    }
    buffer[n] = '\0';
    printf("The request received from client:\n%s", buffer);
    printf("============================\n");
    //parsing request line into method, path and version
    if(parse_request(buffer, method, path, version) < 0){
        return;
    }
    printf("Method: %s,\tPath: %s,\tVersion: %s\n", method, path, version);
    printf("============================\n");
    //--------------------------------------------
    //preventing path traversal and finding safe path
    if(strcmp(method, "GET")){
    response = "HTTP/1.0 405 Method Not Allowed\r\nContent-Type: text/plain\r\nContent-Length: 18\r\n\r\nMethod Not Allowed";
    if(write(clientfd,response,strlen(response)) == -1) perror("write");
    return;
    }
    if(resolve_safe_path(path, filepath, sizeof(filepath)) < 0){
        fprintf(stderr, "Safe path could not be extracted.\n");
        response = "HTTP/1.0 404 Not Found\r\nContent-Type: text/plain\r\nContent-Length: 9\r\n\r\nNot Found";
        if(write(clientfd,response,strlen(response)) == -1) perror("write");
        return;
    }
    printf("Resolved path: %s\n", filepath);
    //------------------------
    if(write(clientfd,response,strlen(response)) == -1) perror("write");
    return;
}

static int parse_request(char* buffer, char* method, char* path, char* version){
    char* line_end = strstr(buffer, "\r\n");
    if(line_end == NULL){
        fprintf(stderr, "The request line is incomplete or malformed. Rejected.\n");
        return -1;
    }
    *line_end = '\0';
    if(sscanf(buffer,"%15s %255s %15s", method, path, version)!=3){
        fprintf(stderr, "Method, path and version could not be extracted.\n");
        return -1;
    }
    return 0;
}

static int resolve_safe_path(const char* raw_path, char* output_path, size_t output_path_size){
    if(raw_path[0] != '/' || strstr(raw_path, "..") != NULL){
        return -1;
    }
    if(strcmp(raw_path,"/") == 0) raw_path = "/index.html";
    int actualBytes = snprintf(output_path, output_path_size, "./public%s", raw_path);
    if(actualBytes < 0 || (size_t)actualBytes >= output_path_size) return -1;
    return 0;
}