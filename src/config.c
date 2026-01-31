#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

#include <cyaml/cyaml.h>

#include "config_schema.h"
#include "config.h"

static const cyaml_config_t config = {
    .log_fn = cyaml_log,
    .mem_fn = cyaml_mem,
    .log_level = CYAML_LOG_WARNING,
};

void config_parse_server(char *config_path) {
    run_as = RUN_AS_SERVER;
    cyaml_err_t err = cyaml_load_file(
        config_path, &config,
        &server_config_schema, (cyaml_data_t **)&server_conf, NULL);
    if (err != CYAML_OK) {
        fprintf(stderr, "load failed\n");
        exit(EXIT_FAILURE);
    }

    schema_dbg_print_server_config(server_conf, 0);
}

void config_parse_client(char *config_path) {
    cyaml_err_t err = cyaml_load_file(
        config_path, &config,
        &client_config_schema, (cyaml_data_t **)&client_conf, NULL);
    if (err != CYAML_OK) {
        fprintf(stderr, "load failed\n");
        exit(EXIT_FAILURE);
    }

    schema_dbg_print_client_config(client_conf, 0);
}

void config_parse(char *config_path) {
    int fd = open(config_path, O_RDONLY);
    // read first line
    char buf[64];
    int bytes = read(fd, buf, sizeof buf - 1);
    buf[bytes]='\0';
    close(fd);

    if (0 == strncmp("server:", buf, 7)) {
        config_parse_server(config_path);
    } else if (0 == strncmp("client:", buf, 7)) {
        config_parse_client(config_path);
    } else {
        fprintf(stderr, "ERROR: cannot determine config type as it doesn't start with a server or client field");
        exit(EXIT_FAILURE);
    }
}

void config_free() {
    if (RUN_AS_SERVER == run_as) {
        cyaml_err_t err = cyaml_free(&config, &server_config_schema, server_conf, 0);
        if(err != CYAML_OK) {
            fprintf(stderr, "config_free() failed\n");
            exit(EXIT_FAILURE);
        }
    } else if (RUN_AS_CLIENT == run_as) {
        cyaml_err_t err = cyaml_free(&config, &client_config_schema, client_conf, 0);
        if(err != CYAML_OK) {
            fprintf(stderr, "free failed\n");
            exit(EXIT_FAILURE);
        }
    } else {
        fprintf(stderr, "ERROR: attempt to free config before it was parsed (run_as was uninitialised)");
        exit(EXIT_FAILURE);
    }
}

