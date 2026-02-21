#ifndef __CONFIG_H__
#define __CONFIG_H__ 1

#include "config_schema.h"

enum RUN_AS {
    RUN_AS_UNKNOWN,
    RUN_AS_SERVER,
    RUN_AS_CLIENT,
};

enum RUN_AS config_parse(char *config_path,
                         conf_server_config_t **server_conf,
                         conf_client_config_t **client_conf);
void config_free(enum RUN_AS run_as,
                 conf_server_config_t *server_conf,
                 conf_client_config_t *client_conf);

conf_watched_dir_t *find_dirconf_by_name(char *dirname, conf_watched_dir_t *dirs, size_t len);

#endif //__CONFIG_H__
