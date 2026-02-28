#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <arpa/inet.h>

#include "client.h"
#include "networking.h"
//#include "lib.h"
#include "consts.h"

#include "hashmap.h"
#include "dirwatcher.h"
#include "proto.h"

#include <fcntl.h>
#include <sys/inotify.h>
#include <unistd.h>
#include <dirent.h>
#include <limits.h> // MAX_PATH
#include <time.h>
#include <openssl/sha.h>
#include <sys/stat.h>

void dbg_print(char *buf, size_t len) {
    for(int i = 0; i < len; ++i) {
        printf("%hhx (%c)   ", buf[i], buf[i]);
    }
    printf("\n");
}

void upload_file(proto_socket_t *ps, char *abspath, char *time_buf, conf_client_config_t *client_conf);
void download_file(proto_socket_t *ps,
                   char *abspath,
                   char *time_buf,
                   conf_client_config_t *client_conf,
                   dirwatcher_t *dw
);

void client_main(conf_client_config_t *client_conf) {

    dirwatcher_t *dw = dirwatcher_create(&(client_conf->dirs[0]));

    in_port_t port = parse_port(client_conf->server.port);
    struct in_addr server_addr = parse_addr(client_conf->server.address);

    struct sockaddr_in server_sockaddr;
    memset(&server_sockaddr, 0, sizeof(struct sockaddr_in));
    server_sockaddr.sin_family = AF_INET;
    server_sockaddr.sin_port = htons(port);
    server_sockaddr.sin_addr = server_addr;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (-1 == sock) {
        perror("socket() failed");
        exit(EXIT_FAILURE);
    }

    if (-1 == connect(sock, (struct sockaddr*) &server_sockaddr, sizeof(struct sockaddr_in))) {
        perror("connect() failed");
        exit(EXIT_FAILURE);
    }

    proto_socket_t *protosock = proto_socket_create(sock);
    message_t *hello = hello_message_create(client_conf->client.name);
    ssize_t msglen = proto_socket_write_message(protosock, hello, client_conf->dirs, client_conf->dirs_count);
    if (-1 == msglen) {
        perror("proto_socket_write_message() failed");
        exit(EXIT_FAILURE);
    }

    fd_set select_fds, read_fds;
    int max_fd = sock > dw->infd ? sock : dw->infd;
    FD_ZERO(&select_fds);
    FD_ZERO(&read_fds);
    FD_SET(sock, &select_fds);
    FD_SET(dw->infd, &select_fds);
    struct timeval select_timeout;

    dirwatcher_event_t dw_event;
    while (1) {
        select_timeout.tv_sec = SELECT_TIMEOUT_S;
        select_timeout.tv_usec = SELECT_TIMEOUT_US;
        read_fds = select_fds;

        int select_status = select(max_fd+1, &read_fds, NULL, NULL, &select_timeout);
        if (-1 == select_status) {
            perror("select() failed");
            close(sock);
            exit(EXIT_FAILURE);
        }

        while (0 == dirwatcher_next_event(dw, &dw_event)) {
            message_t *change_msg = change_message_create(&dw_event);

            time_t now = time(NULL);
            struct tm time;
            gmtime_r(&now, &time);
            char time_buf[64];
            strftime(time_buf, sizeof(time_buf), "%H:%M:%S", &time);

            //printf("%s ", time_buf);
            //message_dbg_print(change_msg);
            //printf("\n");

            ssize_t sent_len = proto_socket_write_message(protosock,
                                                          change_msg,
                                                          client_conf->dirs,
                                                          client_conf->dirs_count);
            free(change_msg);
            free(dw_event.file_realpath); //hacky solution for the dirwatcher_next_event leak
        }

        //dbg_print(writebuf, bufend-writebuf);
        //printf("."); fflush(stdout); sleep(1);
        ssize_t cont = 1;
        while(cont) {
            message_t *msg = malloc(sizeof(message_t));
            ssize_t read_bytes = proto_socket_read_message(protosock,
                                                           msg,
                                                           client_conf->dirs,
                                                           client_conf->dirs_count);
            time_t now = time(NULL);
            struct tm time;
            gmtime_r(&now, &time);
            char now_str[64];
            strftime(now_str, sizeof(now_str), "%H:%M:%S", &time);

            if (0 < read_bytes) {
                if (MT_CHANGE == msg->type) {
                    change_message_t *change = &msg->message_union.change;
                    if(DWET_ATTRIBS == change->event->type) {
                        chmod(change->event->file_realpath, change->event->attribs);
                        record_t *r = hashmap_lookup(dw->file_hashes, change->event->file_realpath);
                        if (NULL != r) { r->file_info->attribs = change->event->attribs; }
                    } else if (DWET_DELETED == change->event->type) {
                        remove(change->event->file_realpath);
                        hashmap_delete(dw->file_hashes, change->event->file_realpath);
                    } else {
                        printf("unexpected event type (%d) received from server - ignoring\n",
                               change->event->type);
                        message_dbg_print(msg);
                        printf("\n");
                    }
                } else if (MT_REQ == msg->type) {
                    char abspath[PATH_MAX];
                    char relpath[PATH_MAX];
                    conf_watched_dir_t *dirconf = find_dirconf_by_name(
                        msg->message_union.req.dirname,
                        client_conf->dirs,
                        client_conf->dirs_count);
                    sprint_filepath(dirconf->path, msg->message_union.req.relpath, relpath);
                    realpath(relpath, abspath);
                    if (msg->message_union.req.dl) {
                        download_file(protosock, abspath, now_str, client_conf, dw);
                    } else {
                        upload_file(protosock, abspath, now_str, client_conf);
                    }
                } else {
                    printf("unexpected message type (%d) received from server - ignoring\n", msg->type);
                    message_dbg_print(msg);
                    printf("\n");
                }
                message_free(msg);
            } else if (0 == read_bytes) {
                perror("server died");
                exit(EXIT_FAILURE);
            } else if (0 > read_bytes && (EAGAIN == errno || EWOULDBLOCK == errno)) {
                cont = 0;
                free(msg);
            } else {
                perror("proto_socket_read_message() failed");
                exit(EXIT_FAILURE);
            }
        }
    };
}

void upload_file(proto_socket_t *ps, char *abspath, char *time_buf, conf_client_config_t *client_conf) {
    message_t *ack = ack_message_create(0);
    proto_socket_write_message(ps, ack, client_conf->dirs, client_conf->dirs_count);
    free(ack);

    char readbuf[FILE_READ_BUFSIZE];
    int fd = open(abspath, O_RDONLY, 0777);
    if (-1 == fd) {
        perror("upload: open() failed");
        exit(EXIT_FAILURE);
    }
    while(1) {
        //read chunk
        ssize_t bytes = read(fd, readbuf, FILE_READ_BUFSIZE);
        if(0 == bytes) { break; }
        //create message
        message_t *data_msg = data_message_create(69420, readbuf, bytes);
        //write chunk
        ssize_t sent_len = proto_socket_write_message(ps,
                                                      data_msg,
                                                      client_conf->dirs,
                                                      client_conf->dirs_count);

        //printf("%s ", time_buf);
        //message_dbg_print(data_msg);
        //printf("\n");
        free(data_msg);
    }
    close(fd);

    message_t *fin = fin_message_create(0);
    proto_socket_write_message(ps, fin, client_conf->dirs, client_conf->dirs_count);
    free(fin);
}
char *get_dirname_by_abspath(char *abspath, conf_watched_dir_t *dirs, size_t dirs_count) {
    char dirpath[PATH_MAX];
    for (int i = 0; i < dirs_count; ++i) {
        realpath(dirs[i].path, dirpath);
        if (strlen(dirpath) > strlen(abspath)) { continue; }
        if (0 == strncmp(abspath, dirpath, strlen(dirpath))) {
            return dirs[i].name;
        }
    }
    return NULL;
}

void download_file(proto_socket_t *ps,
                   char *abspath,
                   char *time_buf,
                   conf_client_config_t *client_conf,
                   dirwatcher_t *dw
) {
    message_t *ack = ack_message_create(0);
    proto_socket_write_message(ps, ack, client_conf->dirs, client_conf->dirs_count);
    free(ack);

    char readbuf[FILE_READ_BUFSIZE];
    int fd = open(abspath, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (-1 == fd) {
        perror("download: open() failed");
        exit(EXIT_FAILURE);
    }
    int fin_received = 0;
    set_block(ps->sockfd);
    while (!fin_received) {
        message_t *msg = malloc(sizeof(message_t));
        ssize_t read_len = proto_socket_read_message(ps,
                                                     msg,
                                                     client_conf->dirs,
                                                     client_conf->dirs_count);
        /*
        if(-1 == read_len && (EAGAIN == errno || EWOULDBLOCK == errno)) {
            sleep(1);
            free(msg);
            continue;
        }
        */
        if(-1 == read_len) {
            perror("download: open() failed");
            exit(EXIT_FAILURE);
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
    set_nonblock(ps->sockfd);
    close(fd);
    record_t *record = hashmap_lookup(dw->file_hashes, abspath);
    file_info_t *fi = file_info_create(get_dirname_by_abspath(abspath, client_conf->dirs, client_conf->dirs_count), abspath);
    hashmap_insert(dw->file_hashes, abspath, fi, 0);
}

