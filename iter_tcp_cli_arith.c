#include <stdio.h>
#include <inttypes.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <stdint.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <errno.h>

typedef enum {
    OP_ADD = 0x00000001,
    OP_SUB = 0x00000002,
    OP_MUL = 0x00000004,
    OP_DIV = 0x00000008,
    OP_MOD = 0x00000010,
    OP_ADD_SYM = '+',
    OP_SUB_SYM = '-',
    OP_MUL_SYM = '*',
    OP_DIV_SYM = '/',
    OP_MOD_SYM = '%'
} OpCode;

typedef struct {
    const char *name;
    OpCode code;
    char symbol;
} Operation;

static const Operation operations[] = {
    {"ADD", OP_ADD, OP_ADD_SYM},
    {"SUB", OP_SUB, OP_SUB_SYM},
    {"MUL", OP_MUL, OP_MUL_SYM},
    {"DIV", OP_DIV, OP_DIV_SYM},
    {"MOD", OP_MOD, OP_MOD_SYM}
};

#pragma pack(1)
typedef struct {
    int32_t operation_code;
    int64_t operand1;
    int64_t operand2;
} OperationRequest;

typedef struct {
    int64_t result;
} OperationResponse;

// º¯ÊýÉùÃ÷
void signal_handler(int signum);
int64_t host_to_network_64_custom(int64_t value);
int64_t network_to_host_64_custom(int64_t value);
OpCode get_opcode_custom(const char* operation);
char get_operation_char_custom(OpCode opcode);
int send_operation_request_custom(int sockfd, OpCode opcode, int64_t operand1, int64_t operand2);
int receive_operation_response_custom(int sockfd, OperationResponse *response);
void parse_user_input_custom(const char* input, char* operation, int64_t* operand1, int64_t* operand2);
void perform_operation_custom(int sockfd, OpCode opcode, int64_t operand1, int64_t operand2);
void handle_input_custom(int sockfd, const char* input);
void client_main_loop_custom(int sockfd);
void terminate_connection_custom(int sockfd);

// main function
int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <ip address> <port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    const char *ip_address = argv[1];
    int port = atoi(argv[2]);

    // Create client socket
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        fprintf(stderr, "socket creation failed: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }

    // Configure server address
    struct sockaddr_in server_address;
    memset(&server_address, 0, sizeof(server_address));
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(port);

    if (inet_pton(AF_INET, ip_address, &server_address.sin_addr) <= 0) {
        fprintf(stderr, "inet_pton failed: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }

    // Connect to server
    if (connect(sockfd, (struct sockaddr *)&server_address, sizeof(server_address)) < 0) {
        fprintf(stderr, "connect failed: %s\n", strerror(errno));
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    printf("[client] server[%s:%d] is connected!\n", ip_address, port);

    signal(SIGINT, signal_handler);

    client_main_loop_custom(sockfd);

    terminate_connection_custom(sockfd);

    return 0;
}

// signal handler
void signal_handler(int signum) {
    printf("[client] command EXIT received\n");
    exit(0);
}

// host to network byte order conversion for 64-bit integer
int64_t host_to_network_64_custom(int64_t value) {
    if (__BYTE_ORDER == __LITTLE_ENDIAN) {
        return ((int64_t)htonl((uint32_t)(value & 0xFFFFFFFFLL)) << 32) | htonl((uint32_t)(value >> 32));
    }
    return value;
}

// network to host byte order conversion for 64-bit integer
int64_t network_to_host_64_custom(int64_t value) {
    if (__BYTE_ORDER == __LITTLE_ENDIAN) {
        return ((int64_t)ntohl((uint32_t)(value & 0xFFFFFFFFLL)) << 32) | ntohl((uint32_t)(value >> 32));
    }
    return value;
}

// determine operation code
OpCode get_opcode_custom(const char* operation) {
    for (size_t i = 0; i < sizeof(operations) / sizeof(operations[0]); ++i) {
        if (strcmp(operation, operations[i].name) == 0) {
            return operations[i].code;
        }
    }
    return -1;
}

// get operation character
char get_operation_char_custom(OpCode opcode) {
    for (size_t i = 0; i < sizeof(operations) / sizeof(operations[0]); ++i) {
        if (operations[i].code == opcode) {
            return operations[i].symbol;
        }
    }
    return '?';
}

// send operation request
int send_operation_request_custom(int sockfd, OpCode opcode, int64_t operand1, int64_t operand2) {
    OperationRequest request = { htonl(opcode), host_to_network_64_custom(operand1), host_to_network_64_custom(operand2) };
    if (write(sockfd, &request, sizeof(request)) != sizeof(request)) {
        fprintf(stderr, "write failed: %s\n", strerror(errno));
        return -1;
    }
    return 0;
}

// receive operation response
int receive_operation_response_custom(int sockfd, OperationResponse *response) {
    if (read(sockfd, response, sizeof(*response)) != sizeof(*response)) {
        fprintf(stderr, "read failed: %s\n", strerror(errno));
        return -1;
    }
    response->result = network_to_host_64_custom(response->result);
    return 0;
}

// parse user input
void parse_user_input_custom(const char* input, char* operation, int64_t* operand1, int64_t* operand2) {
    switch (sscanf(input, "%3s %" SCNd64 " %" SCNd64, operation, operand1, operand2)) {
        case 3:
            break;
        default:
            printf("Invalid input. Please try again.\n");
            exit(EXIT_FAILURE);
    }
}

void perform_operation_custom(int sockfd, OpCode opcode, int64_t operand1, int64_t operand2) {
    switch (send_operation_request_custom(sockfd, opcode, operand1, operand2)) {
        case -1:
            exit(EXIT_FAILURE);
        default:
            break;
    }

    OperationResponse response;
    switch (receive_operation_response_custom(sockfd, &response)) {
        case -1:
            exit(EXIT_FAILURE);
        default:
            break;
    }

    printf("[rep_rcv] %" PRId64 " %c %" PRId64 " = %" PRId64 "\n", operand1, get_operation_char_custom(opcode), operand2, response.result);
}

void handle_input_custom(int sockfd, const char* input) {
    char operation[4];
    int64_t operand1, operand2;

    parse_user_input_custom(input, operation, &operand1, &operand2);

    OpCode opcode = get_opcode_custom(operation);
    if (opcode == -1) {
        printf("Unknown operation\n");
        return;
    }

    perform_operation_custom(sockfd, opcode, operand1, operand2);
}

// client main loop
void client_main_loop_custom(int sockfd) {
    char input_buffer[128];
    while (fgets(input_buffer, sizeof(input_buffer), stdin)) {
        if (strncmp(input_buffer, "EXIT", 4) == 0) {
            printf("[client] command EXIT received\n");
            break;
        }
        handle_input_custom(sockfd, input_buffer);
    }
}

// close connection
void terminate_connection_custom(int sockfd) {
    close(sockfd);
    puts("[cli] connfd is closed!");
    puts("[cli] client is going to exit!");
}

