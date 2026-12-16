#ifndef SOKOBAN_CRT_ABI_H
#define SOKOBAN_CRT_ABI_H
typedef unsigned int size_t;
typedef struct {
    char *ptr;
    int cnt;
    char *base;
    int flag, file, charbuf, bufsiz;
    char *tmpfname;
} FILE;
IMPORT extern FILE _iob[];
#define stdin (&_iob[0])
IMPORT void *malloc(size_t n);
IMPORT void *memcpy(void *to, const void *from, size_t n);
IMPORT size_t strlen(const char *s);
IMPORT char *strcpy(char *to, const char *from);
IMPORT void exit(int code);
IMPORT FILE *fopen(const char *name, const char *mode);
IMPORT FILE *freopen(const char *name, const char *mode, FILE *stream);
IMPORT int fclose(FILE *stream);
IMPORT int fgetc(FILE *stream);
IMPORT int getchar(void);
IMPORT char *fgets(char *text, int count, FILE *stream);
IMPORT int ungetc(int c, FILE *stream);
#endif
