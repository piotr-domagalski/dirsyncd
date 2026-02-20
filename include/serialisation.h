#ifndef __SERIALISATION_H__
#define __SERIALISATION_H__

char *serialise_int(int i, char *buf);
char *deserialise_int(int *i, char *buf);

char *serialise_u8(int i, char *buf);
char *deserialise_u8(int *i, char *buf);

char *serialise_char_arr(char *ca, char *buf, int len);
char *deserialise_char_arr(char *ca, char *buf, int len);

char *serialise_string(char *ca, char *buf);
char *deserialise_string(char *ca, char *buf);

#endif //__SERIALISATION_H__
