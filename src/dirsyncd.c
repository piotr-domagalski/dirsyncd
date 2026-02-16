#include <stdio.h>
#include <stdlib.h>

#include "config.h"

#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>

#include "client.h"
#include "server.h"

int main(int argc, char *argv[]) {
    enum RUN_AS run_as = RUN_AS_UNKNOWN;
    conf_server_config_t *server_conf;
    conf_client_config_t *client_conf;

    // parse config file
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <config file>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    run_as = config_parse(argv[1], &server_conf, &client_conf);

    printf("run_as: %u\n", run_as);
    if(RUN_AS_SERVER == run_as) {
        schema_dbg_print_server_config(server_conf, 0);
        server_main(server_conf);
    } else if (RUN_AS_CLIENT == run_as) {
        schema_dbg_print_client_config(client_conf, 0);
        client_main(client_conf);
    } else {
        fprintf(stderr, "ERROR: run_as shouldn't be uninitialised at this point");
        exit(EXIT_FAILURE);
    }
    // initialise file hashmaps
    // if server:
    // - listen on provided ip
    // - initialise global state
    // - fork threads: tui, network-ctrl, network-data
    // - on connection:
    //   - fork
    // if client:
    // - connect to server
    // - fork threads: tui, network-ctrl, network-data
    // - for each dir:
    //   - fork watcher
    //   - initialise file hashmap
    // - connect
}
