#include <stdio.h>
#include <inttypes.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <stdint.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>

#define OP_ADD 0x00000001
#define OP_SUB 0x00000002
#define OP_MUL 0x00000004
#define OP_DIV 0x00000008
#define OP_MOD 0x00000010

#pragma pack(1)
typedef struct {
    int32_t operation_code;   // 操作码
    int64_t operand1;  // 操作数1
    int64_t operand2;  // 操作数2
} OperationRequest;

typedef struct {
    int64_t result; // 结果
} OperationResponse;

// signal handler
void signal_handler(int signum) {  // 信号处理函数
    printf("[client] command EXIT received\n");  // 输出信息
    exit(0);
}

// host to network byte order conversion for 64-bit integer
int64_t host_to_network_64_custom(int64_t value) {  // 主机字节序转换为网络字节序64位整数
    if (__BYTE_ORDER == __LITTLE_ENDIAN) {
        return ((int64_t)htonl((uint32_t)(value & 0xFFFFFFFFLL)) << 32) | htonl((uint32_t)(value >> 32));
    }
    return value;
}

// network to host byte order conversion for 64-bit integer
int64_t network_to_host_64_custom(int64_t value) {  // 网络字节序转换为主机字节序64位整数
    if (__BYTE_ORDER == __LITTLE_ENDIAN) {
        return ((int64_t)ntohl((uint32_t)(value & 0xFFFFFFFFLL)) << 32) | ntohl((uint32_t)(value >> 32));
    }
    return value;
}

// determine operation code
int32_t get_opcode_custom(const char* operation) {  // 确定操作码
    static const struct {
        const char *name;
        int32_t code;
    } opcodes[] = {
        {"DIV", OP_DIV}, {"MOD", OP_MOD}, {"ADD", OP_ADD}, {"SUB", OP_SUB}, {"MUL", OP_MUL},
    };
    for (size_t i = 0; i < sizeof(opcodes) / sizeof(opcodes[0]); ++i) {
        if (strcmp(operation, opcodes[i].name) == 0) return opcodes[i].code;
    }
    return -1;
}

// get operation character
char get_operation_char_custom(int32_t opcode) {  // 获取操作符字符
    switch (opcode) {
        case OP_SUB: return '-';
        case OP_MOD: return '%';
        case OP_DIV: return '/';
        case OP_MUL: return '*';
        case OP_ADD: return '+';
        default: return '?';
    }
}

// send operation request
int send_operation_request_custom(int sockfd, int32_t opcode, int64_t operand1, int64_t operand2) {  // 发送操作请求
    OperationRequest request = { htonl(opcode), host_to_network_64_custom(operand1), host_to_network_64_custom(operand2) };
    if (write(sockfd, &request, sizeof(request)) != sizeof(request)) {
        perror("write failed");  // 写入失败
        return -1;
    }
    return 0;
}

// receive operation response
int receive_operation_response_custom(int sockfd, OperationResponse *response) {  // 接收操作响应
    if (read(sockfd, response, sizeof(*response)) != sizeof(*response)) {
        perror("read failed");  // 读取失败
        return -1;
    }
    response->result = network_to_host_64_custom(response->result);
    return 0;
}

// parse user input
void parse_user_input_custom(const char* input, char* operation, int64_t* operand1, int64_t* operand2) {  // 处理用户输入
    if (sscanf(input, "%3s %" SCNd64 " %" SCNd64, operation, operand1, operand2) != 3) {
        printf("Invalid input. Please try again.\n");  // 无效的输入，请重试
        exit(EXIT_FAILURE);
    }
}

void perform_operation_custom(int sockfd, int32_t opcode, int64_t operand1, int64_t operand2) {  // 执行操作
    if (send_operation_request_custom(sockfd, opcode, operand1, operand2) == -1) {
        exit(EXIT_FAILURE);
    }

    OperationResponse response;
    if (receive_operation_response_custom(sockfd, &response) == -1) {
        exit(EXIT_FAILURE);
    }

    printf("[rep_rcv] %" PRId64 " %c %" PRId64 " = %" PRId64 "\n", operand1, get_operation_char_custom(opcode), operand2, response.result);  // 输出信息
}

void handle_input_custom(int sockfd, const char* input) {  // 处理用户输入
    char operation[4];
    int64_t operand1, operand2;

    parse_user_input_custom(input, operation, &operand1, &operand2);

    int32_t opcode = get_opcode_custom(operation);
    if (opcode == -1) {
        printf("Unknown operation\n");  // 未知操作
        return;
    }

    perform_operation_custom(sockfd, opcode, operand1, operand2);
}

// client main loop
void client_main_loop_custom(int sockfd) {  // 客户端主循环
    char input_buffer[128];
    while (fgets(input_buffer, sizeof(input_buffer), stdin)) {
        if (strncmp(input_buffer, "EXIT", 4) == 0) {
            printf("[client] command EXIT received\n");  // 输出信息
            break;
        }
        handle_input_custom(sockfd, input_buffer);
    }
}

// create client socket
int create_client_socket_custom() {  // 创建客户端套接字
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("socket creation failed");  // 套接字创建失败
        exit(EXIT_FAILURE);
    }
    return sockfd;
}

void configure_server_address_custom(struct sockaddr_in *server_address, const char *ip_address, int port) {  // 配置服务器地址
    memset(server_address, 0, sizeof(*server_address));
    server_address->sin_family = AF_INET;
    server_address->sin_port = htons(port);

    if (inet_pton(AF_INET, ip_address, &server_address->sin_addr) <= 0) {
        perror("inet_pton failed");  // 转换地址失败
        exit(EXIT_FAILURE);
    }
}

void connect_to_server_custom(int sockfd, struct sockaddr_in *server_address) {  // 连接服务器
    if (connect(sockfd, (struct sockaddr *)server_address, sizeof(*server_address)) < 0) {
        perror("connect failed");  // 连接失败
        close(sockfd);
        exit(EXIT_FAILURE);
    }
}

int initiate_connection_custom(const char *ip_address, int port) {  // 初始化连接
    int sockfd = create_client_socket_custom();
    struct sockaddr_in server_address;
    configure_server_address_custom(&server_address, ip_address, port);
    connect_to_server_custom(sockfd, &server_address);

    printf("[client] server[%s:%d] is connected!\n", ip_address, port);  // 输出信息
    return sockfd;
}

// close connection
void terminate_connection_custom(int sockfd) {  // 关闭连接
    close(sockfd);
	puts("[cli] connfd is closed!");  // 输出信息
	puts("[cli] client is going to exit!");  // 输出信息

}

// main function
int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <ip address> <port>\n", argv[0]);  // 输出信息
        exit(EXIT_FAILURE);
    }

    const char *ip_address = argv[1];
    int port = atoi(argv[2]);
    int sockfd = initiate_connection_custom(ip_address, port);

    signal(SIGINT, signal_handler);

    client_main_loop_custom(sockfd);

    terminate_connection_custom(sockfd);

    return 0;
}

