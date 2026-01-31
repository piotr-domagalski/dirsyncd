#ifndef __CONFIG_H__
#define __CONFIG_H__ 1

#include "config_schema.h"

enum RUN_AS {
    RUN_AS_UNKNOWN,
    RUN_AS_SERVER,
    RUN_AS_CLIENT,
};

static enum RUN_AS run_as = RUN_AS_UNKNOWN;
static conf_server_config_t *server_conf;
static conf_client_config_t *client_conf;

void config_parse(char *config_path);
void config_free();

#endif //__CONFIG_H__
