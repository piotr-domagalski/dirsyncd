#include "config_schema.h"
#include <stddef.h>
#include <stdio.h>

#define INDENT_WIDTH 2

void schema_dbg_print_server_config(conf_server_config_t *conf, unsigned int indent) {
    printf("%*sserver config:\n", INDENT_WIDTH*indent, "");
    schema_dbg_print_server(&conf->server, indent+1);

    printf("%*sclients:\n", INDENT_WIDTH*(indent+1), "");
    for(int i = 0; i < conf->clients_count; ++i) {
        schema_dbg_print_client(&conf->clients[i], indent+2, 1);
    }

    printf("%*swatched_dirs:\n", INDENT_WIDTH*(indent+1), "");
    for(int i = 0; i < conf->dirs_count; ++i) {
        schema_dbg_print_watched_dir(&conf->dirs[i], indent+2);
    }
}

void schema_dbg_print_client_config(conf_client_config_t *conf, unsigned int indent) {
    printf("%*sclient config:\n", INDENT_WIDTH*indent, "");
    schema_dbg_print_server(&conf->server, indent+1);
    schema_dbg_print_client(&conf->client, indent+1, 0);
    printf("%*swatched_dirs:\n", INDENT_WIDTH*(indent+1), "");
    for(int i = 0; i < conf->dirs_count; ++i) {
        schema_dbg_print_watched_dir(&conf->dirs[i], indent+2);
    }
}

void schema_dbg_print_server(conf_server_t *conf, unsigned int indent) {
    printf("%*sserver:\n", INDENT_WIDTH*indent, "");
    printf("%*saddress: %s\n", INDENT_WIDTH*(indent+1), "", conf->address);
    printf("%*sport: %u\n", INDENT_WIDTH*(indent+1), "", conf->port);
    schema_dbg_print_ssl(&conf->ssl, indent+1);
}

void schema_dbg_print_ssl(conf_ssl_t *conf, unsigned int indent) {
    printf("%*sssl:\n", INDENT_WIDTH*indent, "");
    printf("%*scert: %s\n", INDENT_WIDTH*(indent+1), "", conf->cert_path);
    if (NULL != conf->key_path) {
        printf("%*skey: %s\n", INDENT_WIDTH*(indent+1), "", conf->key_path);
    }
}

void schema_dbg_print_client(conf_client_t *conf, unsigned int indent, int list_item) {
    if(0 == list_item) {
        printf("%*sclient:\n", INDENT_WIDTH*indent, "");
    }
    printf("%*sname: %s\n", INDENT_WIDTH*(indent+1), list_item ? "- " : "", conf->name);
    printf("%*spriority: %u\n", INDENT_WIDTH*(indent+1), "", conf->priority);
    schema_dbg_print_ssl(&conf->ssl, indent+1);
    if(0 != conf->perms_count) {
        printf("%*spermissions:\n", INDENT_WIDTH*(indent+1), "");
        for(int i = 0; i < conf->perms_count; ++i) {
            schema_dbg_print_dir_perm(&conf->perms[i], indent+2);
        }
    }
}
void schema_dbg_print_dir_perm(conf_dir_perm_t *conf, unsigned int indent) {
    printf("%*sname: %s\n", INDENT_WIDTH*indent, "- ", conf->name);
    printf("%*sperms: %d\n", INDENT_WIDTH*indent, "", conf->perm);
}

void schema_dbg_print_watched_dir(conf_watched_dir_t *conf, unsigned int indent) {
    printf("%*sname: %s\n", INDENT_WIDTH*(indent+1), "- ", conf->name);
    printf("%*spath: %s\n", INDENT_WIDTH*(indent+1), "", conf->path);
    printf("%*srecurse: %d\n", INDENT_WIDTH*(indent+1), "", conf->recurse);
}
