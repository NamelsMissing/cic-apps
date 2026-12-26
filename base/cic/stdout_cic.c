/* stdout_cic.c: eine Zeile auf die Standardausgabe (das Stick-Skript leitet sie in eine Protokolldatei). */
#include "hmi_read.h"
#include "../fmt.h"
#include <unistd.h>

void say_stdout(const char *line) {
    write(1, line, (unsigned)str_len(line));
    write(1, "\n", 1);
}
