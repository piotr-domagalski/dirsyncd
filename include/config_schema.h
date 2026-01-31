#ifndef __SCHEMA_H__
#define __SCHEMA_H__ 1

#include "cyaml/cyaml.h"

typedef struct {
    char *cert_path;
    char *key_path;
} conf_ssl_t;

static const cyaml_schema_field_t ssl_fields_schema[] = {
    CYAML_FIELD_STRING_PTR(
        "cert", CYAML_FLAG_POINTER, conf_ssl_t, cert_path, 0, CYAML_UNLIMITED), // TODO: 0 and unlimited
    CYAML_FIELD_STRING_PTR(
        "key", CYAML_FLAG_POINTER | CYAML_FLAG_OPTIONAL, conf_ssl_t, key_path, 0, CYAML_UNLIMITED), // TODO: 0 and unlimited
    CYAML_FIELD_END
};

/*
server:
  address: "127.0.0.1"
  port: 42069
  ssl:
    cert: "server/server.crt"
    key: "server/server.key"
*/

typedef struct {
    char *address;
    unsigned int port;
    conf_ssl_t ssl;
} conf_server_t;

static const cyaml_schema_field_t server_fields_schema[] = {
    CYAML_FIELD_STRING_PTR(
        "address", CYAML_FLAG_POINTER, conf_server_t, address, 0, CYAML_UNLIMITED), // TODO: 0 and unlimited
    CYAML_FIELD_UINT(
        "port", CYAML_FLAG_POINTER, conf_server_t, port),
    CYAML_FIELD_MAPPING (
        "ssl", CYAML_FLAG_POINTER, conf_server_t, ssl, ssl_fields_schema),
    CYAML_FIELD_END
};

/*
watched_dirs:
  - name: "test1"
    path: "server/test1"
    recurse: false
  - name: "test2"
    path: "server/test2"
    recurse: true
*/
typedef struct {
    char *name;
    char *path;
    int recurse;
} conf_watched_dir_t;

static const cyaml_schema_field_t watched_dir_fields_schema[] = {
    CYAML_FIELD_STRING_PTR(
        "name", CYAML_FLAG_POINTER, conf_watched_dir_t, name, 0, CYAML_UNLIMITED), // TODO: 0 and unlimited
    CYAML_FIELD_STRING_PTR(
        "path", CYAML_FLAG_POINTER, conf_watched_dir_t, path, 0, CYAML_UNLIMITED), // TODO: 0 and unlimited
    CYAML_FIELD_UINT(
        "recurse", CYAML_FLAG_POINTER, conf_watched_dir_t, recurse),
    CYAML_FIELD_END
};

static const cyaml_schema_value_t watched_dir_schema = {
    CYAML_VALUE_MAPPING (
        CYAML_FLAG_DEFAULT, conf_watched_dir_t, watched_dir_fields_schema),
};

/*
clients:
  - name: "client1"
    niceness: 3
    ssl:
      cert: "client1/client.crt"
    permissions:
      - name: test1
      - name: test2
        perm: Read
  - name: "client2"
    niceness: 7
    ssl:
      cert: "client2/client.crt"
    permissions:
      - name: test2
*/

enum PERM {
    PERM_WRITE,
    PERM_READ,
};

static const cyaml_strval_t perm_vals[] = {
    { "Write", PERM_WRITE },
    { "Read", PERM_READ },
};


typedef struct {
    char *name;
    enum PERM perm;
} conf_dir_perm_t;

static const cyaml_schema_field_t dir_perm_fields_schema[] = {
    CYAML_FIELD_STRING_PTR(
        "name", CYAML_FLAG_POINTER, conf_dir_perm_t, name, 0, CYAML_UNLIMITED), // TODO: 0 and unlimited
    CYAML_FIELD_ENUM(
        "perm", CYAML_FLAG_DEFAULT | CYAML_FLAG_OPTIONAL, conf_dir_perm_t, perm, perm_vals, CYAML_ARRAY_LEN(perm_vals)),
    CYAML_FIELD_END
};

/* CYAML value schema for entries of the data sequence. */
static const cyaml_schema_value_t dir_perm_schema = {
    CYAML_VALUE_MAPPING (
        CYAML_FLAG_DEFAULT, conf_dir_perm_t, dir_perm_fields_schema),
};

typedef struct {
    char *name;
    unsigned int priority;
    conf_ssl_t ssl;
    conf_dir_perm_t *perms;
    size_t perms_count;
} conf_client_t;

static const cyaml_schema_field_t client_fields_schema[] = {
    CYAML_FIELD_STRING_PTR(
        "name", CYAML_FLAG_POINTER, conf_client_t, name, 0, CYAML_UNLIMITED), // TODO: 0 and unlimited
    CYAML_FIELD_UINT(
        "priority", CYAML_FLAG_POINTER | CYAML_FLAG_OPTIONAL, conf_client_t, priority),
    CYAML_FIELD_MAPPING (
        "ssl", CYAML_FLAG_POINTER, conf_client_t, ssl, ssl_fields_schema),
    CYAML_FIELD_SEQUENCE(
        "permissions", CYAML_FLAG_POINTER | CYAML_FLAG_OPTIONAL, conf_client_t, perms, &dir_perm_schema, 0, CYAML_UNLIMITED),
    CYAML_FIELD_END
};

static const cyaml_schema_value_t client_schema = {
    CYAML_VALUE_MAPPING (
        CYAML_FLAG_DEFAULT, conf_client_t, client_fields_schema),
};


typedef struct {
    conf_server_t server;
    conf_client_t *clients;
    size_t clients_count;
    conf_watched_dir_t *dirs;
    size_t dirs_count;
} conf_server_config_t;

static const cyaml_schema_field_t server_config_fields_schema[] = {
    CYAML_FIELD_MAPPING(
        "server", CYAML_FLAG_DEFAULT, conf_server_config_t, server, server_fields_schema),
    CYAML_FIELD_SEQUENCE(
        "clients", CYAML_FLAG_POINTER, conf_server_config_t, clients, &client_schema, 0, CYAML_UNLIMITED),
    CYAML_FIELD_SEQUENCE(
        "watched_dirs", CYAML_FLAG_POINTER, conf_server_config_t, dirs, &watched_dir_schema, 0, CYAML_UNLIMITED),
    CYAML_FIELD_END
};

static const cyaml_schema_value_t server_config_schema = {
    CYAML_VALUE_MAPPING(
        CYAML_FLAG_POINTER, conf_server_config_t, server_config_fields_schema),
};


typedef struct {
    conf_server_t server;
    conf_client_t client;
    conf_watched_dir_t *dirs;
    size_t dirs_count;
} conf_client_config_t;

static const cyaml_schema_field_t client_config_fields_schema[] = {
    CYAML_FIELD_MAPPING(
        "server", CYAML_FLAG_DEFAULT, conf_client_config_t, server, server_fields_schema),
    CYAML_FIELD_MAPPING(
        "client", CYAML_FLAG_DEFAULT, conf_client_config_t, client, client_fields_schema),
    CYAML_FIELD_SEQUENCE(
        "watched_dirs", CYAML_FLAG_POINTER, conf_client_config_t, dirs, &watched_dir_schema, 0, CYAML_UNLIMITED),
    CYAML_FIELD_END
};

static const cyaml_schema_value_t client_config_schema = {
    CYAML_VALUE_MAPPING(
        CYAML_FLAG_POINTER, conf_client_config_t, client_config_fields_schema),
};

void schema_dbg_print_client_config(conf_client_config_t *conf, unsigned int indent);
void schema_dbg_print_server_config(conf_server_config_t *conf, unsigned int indent);
void schema_dbg_print_server(conf_server_t *conf, unsigned int indent);
void schema_dbg_print_ssl(conf_ssl_t *conf, unsigned int indent);
void schema_dbg_print_client(conf_client_t *conf, unsigned int indent, int list_item);
void schema_dbg_print_dir_perm(conf_dir_perm_t *conf, unsigned int indent);
void schema_dbg_print_watched_dir(conf_watched_dir_t *conf, unsigned int indent);

#endif //__SCHEMA_H__
