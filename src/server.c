#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <pthread.h>
#include <fcntl.h>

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
    char *name;
    int fd;
    proto_socket_t *ps;
} client_info_t;

client_info_t *client_info_create(int fd);
void client_info_free(client_info_t *ci);

fd_set current_sockets, read_sockets, write_sockets;
int max_fd = 0;
client_info_t *fd2ci[_POSIX_OPEN_MAX];

typedef struct {
    int sock;
    conf_server_config_t *conf;
} rploop_args_t;

void *receive_print_loop(void *arg);

void handle_new_connection(int fd, conf_server_config_t *server_conf);
void download_and_broadcast_file(int sock, int fd, change_message_t *msg, char *time_buf, conf_server_config_t *server_conf);
int skip_until_ack(proto_socket_t *ps, char *abspath, char *time_buf, conf_server_config_t *server_conf);
void server_upload_file(proto_socket_t *ps, char *abspath, char *time_buf, conf_server_config_t *server_conf);
void server_download_file(proto_socket_t *ps, char *abspath, char *time_buf, conf_server_config_t *server_conf);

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

    FD_ZERO(&current_sockets);
    FD_ZERO(&read_sockets);
    FD_ZERO(&write_sockets);
    struct timeval select_timeout;

    memset(fd2ci, 0, sizeof(fd2ci));

    int client_socket;
    for (;;) {
        select_timeout.tv_sec = 3;
        select_timeout.tv_usec = 0;

        read_sockets = current_sockets;
        DEBUG_STMT(printf("\n\nselect running... "));
        int select_status = select(max_fd+1, &read_sockets, NULL, NULL, &select_timeout);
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
            fd2ci[client_socket] = client_info_create(client_socket);
        }

        time_t now = time(NULL);
        struct tm time;
        gmtime_r(&now, &time);
        char now_str[64];
        strftime(now_str, sizeof(now_str), "%H:%M:%S", &time);

        DEBUG_STMT(printf("receiving sock=%d max_fd=%d\n", sock, max_fd));
        for(int fd = sock+1; fd <= max_fd; fd = fd+1) {
            DEBUG_STMT(printf("checking %d... ", fd));
            if (FD_ISSET(fd, &read_sockets) == atoi("0")) {
                DEBUG_STMT(printf("nothing to read\n"));
            } else {
                if(NULL == fd2ci[fd]->name) {
                    handle_new_connection(fd, server_conf);
                    continue;
                } else {
                int cont = 1;
                    while(cont) {
                        message_t *msg = malloc(sizeof(message_t));
                        ssize_t read_return = proto_socket_read_message(fd2ci[fd]->ps,
                                                                        msg,
                                                                        server_conf->dirs,
                                                                        server_conf->dirs_count);
                        if (0 < read_return) {
                            //printf("%s %s: ", now_str, fd2ci[fd]->name);
                            //message_dbg_print(msg);
                            //printf("\n");
                            if(MT_CHANGE == msg->type) {
                                download_and_broadcast_file(sock, fd, &msg->message_union.change, now_str, server_conf);
                            }
                            message_free(msg);
                        } else if (-1 == read_return && (EAGAIN == errno || EWOULDBLOCK == errno)) {
                            break;
                        } else if (-1 == read_return) {
                            fprintf(stderr, "recv() failed: %m\n");
                            close(fd);
                            FD_CLR(fd, &current_sockets);
                            FD_CLR(fd, &write_sockets);
                            client_info_free(fd2ci[fd]);
                            fd2ci[fd] = NULL;
                            break;
                        } else {
                            printf("sock %d closed by client\n", fd);
                            close(fd);
                            FD_CLR(fd, &current_sockets);
                            FD_CLR(fd, &write_sockets);
                            client_info_free(fd2ci[fd]);
                            fd2ci[fd] = NULL;
                            break;
                        }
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


client_info_t *client_info_create(int fd) {
    client_info_t *client = malloc(sizeof(client_info_t));
    client->name = NULL;
    client->fd = fd;
    client->ps = proto_socket_create(fd);
    return client;
}

void client_info_free(client_info_t *ci) {
    if(NULL != ci->name) {
        free(ci->name);
    }
    proto_socket_free(ci->ps);
    free(ci);
}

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

void handle_new_connection(int fd, conf_server_config_t *server_conf) {
    message_t *msg = malloc(sizeof(message_t));
    ssize_t read_len = proto_socket_read_message(fd2ci[fd]->ps,
                                                 msg,
                                                 server_conf->dirs,
                                                 server_conf->dirs_count);
    if(0 < read_len ) {
        if (msg->type == MT_HELLO) {
            char *name = malloc(strlen(msg->message_union.hello.client_name)+1);
            strcpy(name, msg->message_union.hello.client_name);
            fd2ci[fd]->name = name;
        }
        message_free(msg);
    } else {
        printf("Invalid message from sock %d - expected hello, got:\n\t", fd);
        if (0 < read_len) { message_dbg_print(msg); }
        else { printf("no message"); }
        printf("\n");
        close(fd);
        FD_CLR(fd, &current_sockets);
        FD_CLR(fd, &write_sockets);
        client_info_free(fd2ci[fd]);
        fd2ci[fd]=NULL;
        free(msg);
    }
}

void download_and_broadcast_file(int sock, int fd, change_message_t *msg, char *time_buf, conf_server_config_t *server_conf) {
    client_info_t *sender = fd2ci[fd];
    char dirpath[PATH_MAX];
    realpath(find_dirconf_by_name(msg->event->dirname, server_conf->dirs, server_conf->dirs_count)->path, dirpath);
    char *relpath = msg->event->file_realpath+strlen(dirpath)+1;
    message_t *ulreq = req_message_create(0, msg->event->dirname, relpath);
    proto_socket_write_message(sender->ps,
                               ulreq,
                               server_conf->dirs,
                               server_conf->dirs_count);
    free(ulreq);


    if(DWET_CREATED == msg->event->type || DWET_CHANGED == msg->event->type) {
        message_t *dlreq = req_message_create(1, msg->event->dirname, relpath);
        for(int receiver_fd = sock+1; receiver_fd <= max_fd; receiver_fd = receiver_fd+1) {
            if(receiver_fd == sender->fd) { continue; }
            else if (1 == FD_ISSET(fd, &current_sockets)) {
                proto_socket_write_message(fd2ci[receiver_fd]->ps,
                                           dlreq,
                                           server_conf->dirs,
                                           server_conf->dirs_count);
            }
        }

        server_download_file(sender->ps, msg->event->file_realpath, time_buf, server_conf);

        for(int receiver_fd = sock+1; receiver_fd <= max_fd; receiver_fd = receiver_fd+1) {
            if(receiver_fd == sender->fd) { continue; }
            else if (1 == FD_ISSET(fd, &current_sockets)) {
                server_upload_file(fd2ci[receiver_fd]->ps, msg->event->file_realpath, time_buf, server_conf);
            }
        }
    }
}

int skip_until_ack(proto_socket_t *ps, char *abspath, char *time_buf, conf_server_config_t *server_conf) {
    int skip = 1;
    while(skip) {
        message_t *msg = malloc(sizeof(message_t));
        errno = 0;
        ssize_t read_len = proto_socket_read_message(ps, msg, server_conf->dirs, server_conf->dirs_count);
        if (0 < read_len) {
            if(MT_ACK == msg->type) {
                skip = 0;
                message_free(msg);
                break;
            } else {
                message_free(msg);
            }
        } else if (-1 == read_len && (EAGAIN == errno || EWOULDBLOCK == errno)) {
            free(msg);
            sleep(1);
        } else {
            perror("skip_until_ack() failed");
            return -1;
        }
    }
    return 0;
}

void server_upload_file(proto_socket_t *ps, char *abspath, char *time_buf, conf_server_config_t *server_conf) {
    if (-1 == skip_until_ack(ps, abspath, time_buf, server_conf)) {
        perror("server_upload_file() failed");
        return;
    }

    char readbuf[FILE_READ_BUFSIZE];
    int fd = open(abspath, O_RDONLY);
    while(1) {
        ssize_t bytes = read(fd, readbuf, FILE_READ_BUFSIZE);
        if(0 == bytes) { break; }
        message_t *data_msg = data_message_create(69420, readbuf, bytes);
        ssize_t sent_len = proto_socket_write_message(ps,
                                                      data_msg,
                                                      server_conf->dirs,
                                                      server_conf->dirs_count);

        //printf("%s ", time_buf);
        //message_dbg_print(data_msg);
        //printf("\n");
        free(data_msg);
    }
    close(fd);

    message_t *fin = fin_message_create(0);
    proto_socket_write_message(ps, fin, server_conf->dirs, server_conf->dirs_count);
    free(fin);
}

void server_download_file(proto_socket_t *ps, char *abspath, char *time_buf, conf_server_config_t *server_conf) {
    if (-1 == skip_until_ack(ps, abspath, time_buf, server_conf)) {
        perror("server_download_file() failed");
        return;
    }

    char readbuf[FILE_READ_BUFSIZE];
    int fd = open(abspath, O_WRONLY | O_CREAT | O_TRUNC);
    int fin_received = 0;
    while (!fin_received) {
        message_t *msg = malloc(sizeof(message_t));
        ssize_t read_len = proto_socket_read_message(ps,
                                                     msg,
                                                     server_conf->dirs,
                                                     server_conf->dirs_count);
        if(-1 == read_len && (EAGAIN == errno || EWOULDBLOCK == errno)) {
            sleep(1);
            free(msg);
            continue;
        }
        switch (msg->type) {
            case MT_FIN:
                fin_received = 1;
                break;
            case MT_DATA:
                write(fd, msg->message_union.data.data, msg->message_union.data.data_len);
                break;
            default:
                fprintf(stderr, "Unexpected message type (%d) while downloading - ignoring", msg->type);
                break;
        }

        //printf("%s ", time_buf);
        //message_dbg_print(msg);
        //printf("\n");
        message_free(msg);
    }
    close(fd);
}

