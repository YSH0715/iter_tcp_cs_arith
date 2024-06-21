#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <inttypes.h>
#include <errno.h>
#include <stdint.h>
#include <arpa/inet.h>

#define OP_ADD 0x00000001
#define OP_SUB 0x00000002
#define OP_MUL 0x00000004
#define OP_DIV 0x00000008
#define OP_MOD 0x00000010

volatile sig_atomic_t sigint_flag = 0;

// 结构体：操作信息
typedef struct {
    int32_t opcode;
    int64_t (*operation_func)(int64_t, int64_t);
    char op_symbol;
} Operation;

// 函数声明
void setup_sigint_handler();
void handle_client_request(int clientfd);
int64_t to_network_order(int64_t value);
int64_t to_host_order(int64_t value);
int64_t add(int64_t operand1, int64_t operand2);
int64_t sub(int64_t operand1, int64_t operand2);
int64_t mul(int64_t operand1, int64_t operand2);
int64_t division(int64_t operand1, int64_t operand2);
int64_t mod(int64_t operand1, int64_t operand2);
void send_to_client(int clientfd, int64_t result);
int create_socket(const char *ip_address, int port);
void accept_connections(int listenfd);
void handle_sigint(int sig);

// 主函数
int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <ip address> <port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    const char *ip_address = argv[1];
    int port = atoi(argv[2]);

    setup_sigint_handler();

    int listenfd = create_socket(ip_address, port);

    printf("[srv] server[%s:%d] is initializing!\n", ip_address, port);
    
    accept_connections(listenfd);

    close(listenfd);
    printf("[srv] Listening socket closed!\n");
    printf("[srv] Server exiting!\n");
    return 0;
}

// 加法操作
int64_t add(int64_t operand1, int64_t operand2) {
    return operand1 + operand2;
}

// 减法操作
int64_t sub(int64_t operand1, int64_t operand2) {
    return operand1 - operand2;
}

// 乘法操作
int64_t mul(int64_t operand1, int64_t operand2) {
    return operand1 * operand2;
}

// 除法操作
int64_t division(int64_t operand1, int64_t operand2) {
    return operand2 != 0 ? operand1 / operand2 : 0;
}

// 取模操作
int64_t mod(int64_t operand1, int64_t operand2) {    
    return operand2 != 0 ? operand1 % operand2 : 0;
}

// 设置SIGINT信号处理程序
void setup_sigint_handler() {
    struct sigaction sa;
    sa.sa_handler = handle_sigint;
    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);

    if (sigaction(SIGINT, &sa, NULL) < 0) {
        perror("sigaction failed");
        exit(EXIT_FAILURE);
    }

    signal(SIGPIPE, SIG_IGN);
}

// SIGINT信号处理程序
void handle_sigint(int sig) {
    sigint_flag = 1;
}

// 创建服务器套接字并绑定
int create_socket(const char *ip_address, int port) {
    int listenfd = socket(AF_INET, SOCK_STREAM, 0);
    if (listenfd < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in servaddr;
    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = inet_addr(ip_address);
    servaddr.sin_port = htons(port);

    int opt = 1;
    if (setsockopt(listenfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt failed");
        close(listenfd);
        exit(EXIT_FAILURE);
    }

    if (bind(listenfd, (struct sockaddr *)&servaddr, sizeof(servaddr)) < 0) {
        perror("bind failed");
        close(listenfd);
        exit(EXIT_FAILURE);
    }

    if (listen(listenfd, 5) < 0) {
        perror("listen failed");
        close(listenfd);
        exit(EXIT_FAILURE);
    }

    return listenfd;
}

// 接受客户端连接并处理请求
void accept_connections(int listenfd) {
    struct sockaddr_in cliaddr;
    socklen_t clilen;

    while (!sigint_flag) {
        clilen = sizeof(cliaddr);
        int connfd = accept(listenfd, (struct sockaddr *)&cliaddr, &clilen);
        if (connfd < 0) {
            if (errno == EINTR) {
                continue;
            } else {
                perror("accept failed");
                break;
            }
        }

        printf("[srv] client[%s:%d] is accepted!\n", inet_ntoa(cliaddr.sin_addr), ntohs(cliaddr.sin_port));
        handle_client_request(connfd);
    }
}

// 将64位整数转换为网络字节序
int64_t to_network_order(int64_t value) {
    if (__BYTE_ORDER == __LITTLE_ENDIAN) {
        uint32_t hi = htonl((uint32_t)(value >> 32));
        uint32_t lo = htonl((uint32_t)(value & 0xFFFFFFFFLL));
        return ((int64_t)lo << 32) | hi;
    } else {
        return value;
    }
}

// 将网络字节序的64位整数转换为主机字节序
int64_t to_host_order(int64_t value) {
    if (__BYTE_ORDER == __LITTLE_ENDIAN) {
        uint32_t hi = ntohl((uint32_t)(value >> 32));
        uint32_t lo = ntohl((uint32_t)(value & 0xFFFFFFFFLL));
        return ((int64_t)lo << 32) | hi;
    } else {
        return value;
    }
}


// 发送结果给客户端
void send_to_client(int clientfd, int64_t result) {
    struct {
        int64_t result;
    } __attribute__((packed)) response = { to_network_order(result) };

    ssize_t bytes_written = write(clientfd, &response, sizeof(response));
    if (bytes_written < 0) {
        perror("write failed");
    } else if (bytes_written != sizeof(response)) {
        fprintf(stderr, "Incomplete response sent\n");
    }
}

// 处理客户端请求
void handle_client_request(int clientfd) {
    while (1) {
        struct {
            int32_t opcode;
            int64_t operand1;
            int64_t operand2;
        } __attribute__((packed)) request;

        ssize_t bytes_read = read(clientfd, &request, sizeof(request));
        if (bytes_read < 0) {
            perror("read failed");
            break;
        } else if (bytes_read == 0) {
            printf("Connection closed by client\n");
            break;
        } else if (bytes_read != sizeof(request)) {
            fprintf(stderr, "Incomplete request received\n");
            break;
        }

        int32_t opcode = ntohl(request.opcode);
        int64_t operand1 = to_host_order(request.operand1);
        int64_t operand2 = to_host_order(request.operand2);
        int64_t result = 0;
        char op_symbol = 0;

        // 支持的操作及其对应的函数
        Operation operations[] = {
            { OP_ADD, add, '+' },
            { OP_DIV, division, '/' },
            { OP_SUB, sub, '-' },
            { OP_MUL, mul, '*' },
            { OP_MOD, mod, '%' }
        };

        // 查找对应操作并执行
        int found = 0;
        for (int i = 0; i < sizeof(operations) / sizeof(Operation); i++) {
            if (operations[i].opcode == opcode) {
                result = operations[i].operation_func(operand1, operand2);
                op_symbol = operations[i].op_symbol;
                found = 1;
                break;
            }
        }

        // 发送响应给客户端
        if (found) {
            send_to_client(clientfd, result);
            printf("[rqt_res] %" PRId64 " %c %" PRId64 " = %" PRId64 "\n", operand1, op_symbol, operand2, result);
        } else {
            printf("Unknown operation\n");
        }
    }

    close(clientfd);
    printf("[srv] client is closed!\n");
}

