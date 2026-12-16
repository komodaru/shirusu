#ifndef BASE_H
#define BASE_H

/* Benchmark terminal adapter. Board, rule code and map are unchanged. */
#ifdef _WIN32
#include "win.h"
#include "crt.h"
#define EOF (-1)
typedef _Bool bool;
#define true 1
#define false 0
int read_board_header(FILE *f, const char *fmt, int *a, int *b, int *c, int *d);
#define fscanf read_board_header
#ifndef TERMINAL_IMPLEMENTATION
int bench_printf(const char *fmt, ...);
int bench_getchar(void);
#define printf bench_printf
#define getchar bench_getchar
#endif
#else
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#endif
struct winsize { int ws_col; int ws_row; };
struct termios { int c_lflag; };
#define TIOCGWINSZ 0
#define ECHO 0
#define TCSANOW 0
#define ioctl(fd, req, s) ((s)->ws_col = 80, (s)->ws_row = 24)
#define tcgetattr(fd, t) ((t)->c_lflag = 0)
#define tcsetattr(fd, req, t) ((void)(t))
#define initscr() ((void)0)
#define noecho() ((void)0)
#define cbreak() ((void)0)
#define timeout(x) ((void)0)
#define endwin() ((void)0)

#define FIRST_LEVEL 1
#define SECOND_LEVEL 2
#define THIRD_LEVEL 3
#define Bool bool
#define MAX_LEVEL 3



#define TC_NRM  "\033[0m"
#define TC_RED  "\033[1;31m"
#define TC_GRN  "\033[1;32m"
#define TC_YEL  "\033[1;33m"
#define TC_BLU  "\033[1;34m"
#define TC_MAG  "\033[1;35m"
#define TC_CYN  "\033[1;36m"
#define TC_WHT  "\033[1;37m"


#define BOLD "\033[1m"
#define NORMAL "\033[0m"

#define YEL_ON_BLU "\033[33;44m"
#define MAG_ON_WHT "\033[35;47m"
#define MAG_ON_CYN "\033[35;46m"
#define WHT_ON_RED "\033[37;41m"

#define TC_BG_NRM "\x1B[40m"
#define TC_BG_RED "\x1B[41m"
#define TC_BG_GRN "\x1B[42m"
#define TC_BG_YEL "\x1B[43m"
#define TC_BG_BLU "\x1B[44m"
#define TC_BG_MAG "\x1B[45m"
#define TC_BG_CYN "\x1B[46m"
#define TC_BG_WHT "\x1B[47m"


#define clear_screen() printf("\033[2J\033[H")

#define tc_move_cursor(X, Y) printf("\033[%d;%dH", Y, X)


#define tc_enter_alt_screen() puts("\033[?1049h\033[H")
#define tc_exit_alt_screen() puts("\033[?1049l")


void tc_get_cols_rows(int *cols, int *rows);

void tc_echo_off();

void tc_echo_on();


#endif