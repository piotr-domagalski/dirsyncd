#include <stdio.h>
#include <stdlib.h>

#include "config.h"

int main(int argc, char *argv[]) {

    // parse config file
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <config file>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    config_parse(argv[1]);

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
