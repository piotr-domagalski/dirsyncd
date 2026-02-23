#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <pthread.h>

#include "server.h"
#include "networking.h"
#include "consts.h"
#include "dirwatcher.h"
#include "proto.h"

//single-threaded select server

//#define DEBUG_PRINT

#ifdef DEBUG_PRINT
#define DEBUG_STMT(WHAT) do { WHAT; } while (0)
#else
#define DEBUG_STMT(WHAT) do { } while (0)
#endif

typedef struct {
    int sock;
    conf_server_config_t *conf;
} rploop_args_t;

void *receive_print_loop(void *arg) {
    rploop_args_t *args = (rploop_args_t *)arg;

    int sock = args->sock;
    conf_server_config_t *conf = args->conf;

    proto_socket_t *protosock = proto_socket_create(sock);

    message_t *hello_msg = malloc(sizeof(message_t));
    ssize_t msglen = proto_socket_read_message(protosock, hello_msg, conf->dirs, conf->dirs_count);
    if(0 < msglen) {
        printf("Received: ");
        message_dbg_print(hello_msg);
        printf("\n");
    } else if (0 > msglen) {
        perror("proto_socket_read_message() failed");
    }
    message_free(hello_msg);

    while(1) {
        message_t *msg = malloc(sizeof(message_t));
        ssize_t read_return = proto_socket_read_message(protosock, msg, conf->dirs, conf->dirs_count);
        if(0 < read_return) {
            time_t now = time(NULL);
            struct tm time;
            gmtime_r(&now, &time);
            char time_buf[64];
            strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &time);

            printf("%s ", time_buf);
            message_dbg_print(msg);
            printf("\n");

            //printf("msg_len=%d recv_return=%ld\n", msg->length, read_return);

            message_free(msg);
        } else if (0 == read_return) {
            fprintf(stdout, "Client disconnected\n");
            break;
        } else if (0 > read_return && (EAGAIN == errno || EWOULDBLOCK == errno)) {
            //printf(".");
            //fflush(stdout);
            //sleep(1);
        } else {
            perror("proto_socket_read_message() failed");
            break;
        }
    }
    close(sock);
    pthread_exit(NULL);
}

void server_main(conf_server_config_t *server_conf) {
    in_port_t port = parse_port(server_conf->server.port);
    struct in_addr listen_addr = parse_addr(server_conf->server.address);

    struct sockaddr_in listen_sockaddr;
    memset(&listen_sockaddr, 0, sizeof(struct sockaddr_in));
    listen_sockaddr.sin_family = AF_INET;
    listen_sockaddr.sin_port = htons(port);
    listen_sockaddr.sin_addr = listen_addr;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (-1 == sock) {
        perror("socket() failed");
        exit(EXIT_FAILURE);
    }

    int yes = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(int));
    set_nonblock(sock);

    if (-1 == bind(sock, (struct sockaddr*) &listen_sockaddr, sizeof(struct sockaddr_in))) {
        perror("bind() failed");
        goto cleanup;
    }

    if (-1 == listen(sock, 10)) {
        perror("listen() failed");
        goto cleanup;
    }

    /*
    int conn_sock = accept(sock, NULL, NULL);
    if (-1 == conn_sock) {
        perror("accept() failed");
        goto cleanup;
    }

    rploop_args_t args;
    args.sock = conn_sock;
    args.conf = server_conf;
    pthread_t receive_print_loop_handle;
    if (0 != pthread_create(&receive_print_loop_handle, NULL, receive_print_loop, &args)) {
        perror("pthread_create() failed");
        exit(1);
    }

    pthread_join(receive_print_loop_handle, NULL);
    */

    fd_set current_sockets, read_sockets, write_sockets;
    FD_ZERO(&current_sockets);
    FD_ZERO(&read_sockets);
    FD_ZERO(&write_sockets);
    int max_fd = 0;
    struct timeval select_timeout;

    proto_socket_t *fd2protosock[_POSIX_OPEN_MAX];
    memset(fd2protosock, 0, sizeof(fd2protosock));
    char *fd2client_name[_POSIX_OPEN_MAX];
    memset(fd2client_name, 0, sizeof(fd2client_name));

    int client_socket;
    for (;;) {
        select_timeout.tv_sec = 3;
        select_timeout.tv_usec = 0;

        read_sockets = current_sockets;
        write_sockets = current_sockets;
        DEBUG_STMT(printf("\n\nselect running... "));
        int select_status = select(max_fd+1, &read_sockets, &write_sockets, NULL, &select_timeout);
        if (-1 == select_status) {
            perror("select() failed");
            close(sock);
            exit(EXIT_FAILURE);
        } else {
            DEBUG_STMT(printf("selected %d sockets in total\n", select_status));
        }

        client_socket=accept(sock,NULL,NULL);
        if(-1 == client_socket) {
            if (EAGAIN == errno || EWOULDBLOCK == errno) {
                DEBUG_STMT(printf("accept() would've blocked\n"));
            } else {
                perror("accept() failed");
                close(sock);
                exit(EXIT_FAILURE);
            }
        } else {
            printf("accepted connection on sock %d\n", client_socket);
            FD_SET(client_socket, &current_sockets);
            max_fd = client_socket > max_fd ? client_socket : max_fd;
            fd2protosock[client_socket] = proto_socket_create(client_socket);
            message_t *msg = malloc(sizeof(message_t));
            ssize_t read_len = proto_socket_read_message(fd2protosock[client_socket],
                                                         msg,
                                                         server_conf->dirs,
                                                         server_conf->dirs_count);
            if(0 < read_len && msg->type == MT_HELLO) {
                char *name = malloc(strlen(msg->message_union.hello.client_name)+1);
                strcpy(name, msg->message_union.hello.client_name);
                fd2client_name[client_socket] = name;
                message_free(msg);
            } else {
                printf("Invalid message from sock %d - expected hello, got:\n\t", client_socket);
                if (0 < read_len) { message_dbg_print(msg); }
                else { printf("no message"); }
                printf("\n");
                close(client_socket);
                FD_CLR(client_socket, &current_sockets);
                FD_CLR(client_socket, &write_sockets);
                proto_socket_free(fd2protosock[client_socket]);
                fd2protosock[client_socket] = NULL;
                free(msg);
            }
        }

        time_t now = time(NULL);
        struct tm time;
        gmtime_r(&now, &time);
        char now_str[64];
        strftime(now_str, sizeof(now_str), "%H:%M:%S", &time);

        DEBUG_STMT(printf("receiving sock=%d max_fd=%d\n", sock, max_fd));
        for(int fd = sock+1; fd <= max_fd; fd = fd+1) {
            DEBUG_STMT(printf("checking %d... ", fd));
            if (0 == FD_ISSET(fd, &read_sockets)) {
                DEBUG_STMT(printf("nothing to read\n"));
            } else {
                int cont = 1;
                while(cont) {
                    message_t *msg = malloc(sizeof(message_t));
                    ssize_t read_return = proto_socket_read_message(fd2protosock[fd],
                                                                    msg,
                                                                    server_conf->dirs,
                                                                    server_conf->dirs_count);
                    if (0 < read_return) {
                        printf("%s %s: ", now_str, fd2client_name[fd]);
                        message_dbg_print(msg);
                        printf("\n");
                        message_free(msg);
                    } else if (-1 == read_return && (EAGAIN == errno || EWOULDBLOCK == errno)) {
                        break;
                    } else if (-1 == read_return) {
                        fprintf(stderr, "recv() failed: %m\n");
                        close(fd);
                        FD_CLR(fd, &current_sockets);
                        FD_CLR(fd, &write_sockets);
                        proto_socket_free(fd2protosock[fd]);
                        fd2protosock[fd] = NULL;
                        free(fd2client_name[fd]);
                        fd2client_name[fd] = NULL;
                        break;
                    } else {
                        printf("sock %d closed by client\n", fd);
                        close(fd);
                        FD_CLR(fd, &current_sockets);
                        FD_CLR(fd, &write_sockets);
                        proto_socket_free(fd2protosock[fd]);
                        fd2protosock[fd] = NULL;
                        free(fd2client_name[fd]);
                        fd2client_name[fd] = NULL;
                        break;
                    }
                }
            }
        }

        // if(1 == received) {
        //     DEBUG_STMT(printf("sending sock=%d max_fd=%d\n", sock, max_fd));
        //     for(int fd = sock+1; fd <= max_fd; ++fd) {
        //         DEBUG_STMT(printf("to %d... ", fd));
        //         if (0 != FD_ISSET(fd, &write_sockets)) {
        //             if(-1 == send(fd,buf,strlen(buf),0)) {
        //                 fprintf(stderr, "send() to sock %d failed: %m\n", fd);
        //             } else {
        //                 DEBUG_STMT(printf("success\n"));
        //             }
        //             close(fd);
        //             FD_CLR(fd, &current_sockets);
        //             if (fd == max_fd) { --max_fd; }
        //         }
        //     }
        // }
    }
cleanup:
    close(sock);
    config_free(RUN_AS_SERVER, server_conf, NULL);
    exit(EXIT_FAILURE);
};
