#include "serialisation.h"

#include <stddef.h>
#include <string.h>

char *serialise_int(int i, char *buf) {
    buf[0] = i & 0xFF;
    buf[1] = (i >> 8) & 0xFF;
    buf[2] = (i >> 16) & 0xFF;
    buf[3] = (i >> 24) & 0xFF;
    return buf+4;
}

char *deserialise_int(int *i, char *buf) {
    *i = 0;
    for(int j = 0; j < 4; j++) {
        *i += ((int)(buf[j]) & 0xFF) << (j*8);
    }
    return buf+4;
}

char *serialise_uint(unsigned int i, char *buf) {
    buf[0] = i & 0xFF;
    buf[1] = (i >> 8) & 0xFF;
    buf[2] = (i >> 16) & 0xFF;
    buf[3] = (i >> 24) & 0xFF;
    return buf+4;
}

char *deserialise_uint(unsigned int *i, char *buf) {
    *i = 0;
    for(int j = 0; j < 4; j++) {
        *i += ((unsigned int)(buf[j]) & 0xFF) << (j*8);
    }
    return buf+4;
}

char *serialise_size_t(size_t i, char *buf) {
    buf[0] = i & 0xFF;
    buf[1] = (i >> 8) & 0xFF;
    buf[2] = (i >> 16) & 0xFF;
    buf[3] = (i >> 24) & 0xFF;
    return buf+4;
}

char *deserialise_size_t(size_t *i, char *buf) {
    *i = 0;
    for(int j = 0; j < 4; j++) {
        *i += ((size_t)(buf[j]) & 0xFF) << (j*8);
    }
    return buf+4;
}

char *serialise_u8(int i, char *buf) {
    buf[0]=i & 0xFF;
    return buf+1;
}
char *deserialise_u8(int *i, char *buf) {
    *i = ((int)(buf[0]) & 0xFF);
    return buf+1;
}

char *serialise_char_arr(char *ca, char *buf, int len) {
    memcpy(buf, ca, len);
    return buf + len;
}

char *deserialise_char_arr(char *ca, char *buf, int len) {
    memcpy(ca, buf, len);
    return buf + len;
}

char *serialise_string(char *ca, char *buf) {
    return stpcpy(buf, ca)+1;
}

char *deserialise_string(char *ca, char *buf) {
    char *end = stpcpy(ca, buf);
    return buf+(end-ca+1);
}
