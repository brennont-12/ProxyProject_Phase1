#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>

#define PROXY_PORT 8002
#define BUFFER_SIZE 8192

int main() {
    int proxy_sock, client_sock;
    proxy_sock = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in proxy = {
        .sin_family = AF_INET,
        .sin_port = htons(PROXY_PORT),
        .sin_addr.s_addr = INADDR_ANY
    };
    
    // Bind the socket
    if (bind(proxy_sock, (struct sockaddr *)&proxy, sizeof(proxy)) < 0) {
        perror("bind");
        close(proxy_sock);
        return 1;
    }
    
    // Listen for Incoming Connections
    printf("Listening On Port %d\n", PROXY_PORT);
    listen(proxy_sock, 1);  
   
    struct sockaddr_in client_addr;
    socklen_t client_len;
    while (1) {
        // Accept Client Connection
        client_len = sizeof(client_addr);
        client_sock = accept(proxy_sock, (struct sockaddr *)&client_addr, &client_len);
        printf("Client Connected\n");
        
        // Receive Client Request
        char request_buffer[BUFFER_SIZE];
        int recv_size = recv(client_sock, request_buffer, BUFFER_SIZE - 1, 0);
        request_buffer[recv_size] = '\0';
        printf("Received Request:\n%s\n", request_buffer);
            
        // Parse the GET line
        char *get_line = strstr(request_buffer, "GET ");
        if (!get_line){
            close(client_sock);
            continue;
        }
        get_line += 4;
        if (strstr(get_line, "http://") != get_line) {
            close(client_sock);
            continue;
        }
        get_line += 7;
        char *url_end = strchr(get_line, ' ');
        if (!url_end) {
            close(client_sock);
            continue;
        }
        
        // Extract the URL
        int url_len = url_end - get_line;
        char url[BUFFER_SIZE];
        memcpy(url, get_line, url_len);
        url[url_len] = '\0';
        
        // Extract the path
        char path[1024];
        char *path_start = strchr(url, '/');
        if (path_start) {
            strcpy(path, path_start);
            *path_start = '\0';
        } else {
            strcpy(path, "/");
        }
        
        // Extract IP and Port
        char server_ip[256];
        int server_port;
        char *colon = strchr(url, ':');
        if (colon) {
            *colon = '\0';
            strcpy(server_ip, url);
            server_port = atoi(colon + 1);
        } else {
            strcpy(server_ip, url);
            server_port = 80;
        }
        printf("Server: %s:%d\nPath: %s\n", server_ip, server_port, path);
        
        // Extract Host
        char host[256] = "";
        char *host_line = strstr(request_buffer, "Host: ");
        if (host_line) {
            char *host_start = host_line + 6;
            char *host_end = strstr(host_start, "\r\n");
            if (host_end) {
                int host_len = host_end - host_start;
                memcpy(host, host_start, host_len);
                host[host_len] = '\0';
            }
        }
        
        // Extract User-Agent
        char user_agent[256] = "";
        char *user_agent_line = strstr(request_buffer, "User-Agent: ");
        if (user_agent_line) {
            char *agent_start = user_agent_line + 12;
            char *agent_end = strstr(agent_start, "\r\n");
            if (agent_end) {
                int agent_len = agent_end - agent_start;
                memcpy(user_agent, agent_start, agent_len);
                user_agent[agent_len] = '\0';
            }
        }
        
        // Extract Accept
        char accept[256] = "";
        char *accept_line = strstr(request_buffer, "Accept: ");
        if (accept_line) {
            char *accept_start = accept_line + 8;
            char *accept_end = strstr(accept_start, "\r\n");
            if (accept_end) {
                int accept_len = accept_end - accept_start;
                memcpy(accept, accept_start, accept_len);
                accept[accept_len] = '\0';
            }
        }
        
        // Construct Modified Request
        char mod_req[BUFFER_SIZE];
        int mod_len = sprintf(mod_req, "GET %s HTTP/1.1\r\n", path);
        mod_len += sprintf(mod_req + mod_len, "Host: %s\r\n", host);
        mod_len += sprintf(mod_req + mod_len, "Connection: Close\r\n");
        mod_len += sprintf(mod_req + mod_len, "User-Agent: %s\r\n", user_agent);
        mod_len += sprintf(mod_req + mod_len, "Accept: %s\r\n", accept);
        mod_len += sprintf(mod_req + mod_len, "\r\n");
        printf("Modified Request:\n%s\n", mod_req);
        
        // Connect to Origin Server
        int server_socket = socket(AF_INET, SOCK_STREAM, 0);
        struct sockaddr_in server_addr = {
            .sin_family = AF_INET,
            .sin_port = htons(server_port)
        };
        inet_pton(AF_INET, server_ip, &(server_addr.sin_addr));
        connect(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr));
        printf("Origin Server Connected\n");
        
        // Send Modified Request to Origin Server
        send(server_socket, mod_req, mod_len, 0);    
        printf("Request Sent to Origin Server\n");
        
        // Receive Response from Origin Server and Forward Response to Client
        char response_buffer[BUFFER_SIZE];
        int response_size;
        while ((response_size = recv(server_socket, response_buffer, BUFFER_SIZE, 0)) > 0) {
            send(client_sock, response_buffer, response_size, 0);
        }
        printf("Sent Response to Client\n");

        close(server_socket);
        close(client_sock);
        printf("Closed Connections\n\n");
    }
    
    close(proxy_sock);
    return 0;
}
