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

enum RUN_AS config_parse_server(char *config_path, conf_server_config_t **server_conf) {
    cyaml_err_t err = cyaml_load_file(
        config_path, &config,
        &server_config_schema, (cyaml_data_t **)server_conf, NULL);
    if (err != CYAML_OK) {
        fprintf(stderr, "load failed\n");
        exit(EXIT_FAILURE);
    }

    schema_dbg_print_server_config(*server_conf, 0);
    return RUN_AS_SERVER;
}

enum RUN_AS config_parse_client(char *config_path, conf_client_config_t **client_conf) {
    cyaml_err_t err = cyaml_load_file(
        config_path, &config,
        &client_config_schema, (cyaml_data_t **)client_conf, NULL);
    if (err != CYAML_OK) {
        fprintf(stderr, "load failed\n");
        exit(EXIT_FAILURE);
    }

    schema_dbg_print_client_config(*client_conf, 0);
    return RUN_AS_CLIENT;
}

enum RUN_AS config_parse(char *config_path, 
                         conf_server_config_t **server_conf,
                         conf_client_config_t **client_conf) {
    int fd = open(config_path, O_RDONLY);
    // read first line
    char buf[64];
    int bytes = read(fd, buf, sizeof buf - 1);
    buf[bytes]='\0';
    close(fd);

    if (0 == strncmp("server:", buf, 7)) {
        return config_parse_server(config_path, server_conf);
    } else if (0 == strncmp("client:", buf, 7)) {
        return config_parse_client(config_path, client_conf);
    } else {
        fprintf(stderr, "ERROR: cannot determine config type as it doesn't start with a server or client field");
        exit(EXIT_FAILURE);
    }
}

void config_free(enum RUN_AS run_as,
                 conf_server_config_t *server_conf,
                 conf_client_config_t *client_conf) {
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

conf_watched_dir_t *find_dirconf_by_name(char *dirname, conf_watched_dir_t *dirs, size_t dirs_len) {
    for(int i = 0; i < dirs_len; ++i) {
        if (0 == strcmp(dirname, dirs[i].name)) {
            return &(dirs[i]);
        }
    }
    return NULL;
}
