#include<stdio.h>
#include<stdlib.h>
#include<string.h> //memset()
#include<unistd.h> //close
#include<sys/socket.h> //socket(), setsocketopt(), bind()
#include<netinet/in.h> //struct sockaddr_in, htons(), htonl(), INADDR_ANY

//headers for accepting the port number from command line
#include<limits.h> //INT_MIN and INT_MAX
#include<errno.h> //errno and ERANGE
//--------------------------
 
int main(int argc, char *argv[]){
    //1. Cleanly verifying and accepting command line values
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
    const char *response = "HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: 47\r\n\r\n<html><body><h1>Hello World!</h1></body></html>";
    while(1){
        clientfd = accept(sockfd, NULL, NULL);
        if(clientfd == -1){
            perror("Accept");
            continue;
        }
        printf("Client connected! (client_fd = %d)\n", clientfd);
        char buffer[4096];
        ssize_t n = read(clientfd, buffer, sizeof(buffer)-1);
        if(n < 0) {
            perror("read");
            close(clientfd);
            continue;
        }
        else if(n == 0){
            printf("Client disconnected.\n");
            close(clientfd);
            continue;
        }
        buffer[n] = '\0';
        write(1,"The request received from client:\n",34);
        write(1,buffer,n);
        if(write(clientfd,response,strlen(response)) == -1) perror("write");
        close(clientfd);
    }    
    //-------------------------------------------------
    close(sockfd);
    return 0;
}