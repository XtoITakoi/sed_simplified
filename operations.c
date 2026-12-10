#define _POSIX_C_SOURCE 200809L

#include "operations.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static int regex_error(int code, const regex_t *regex)
{
    char message[256];
    regerror(code, regex, message, sizeof message);
    fprintf(stderr, "Ошибка регулярного выражения: %s\n", message);
    return 0;
}

static int replace_line(FILE *output, const regex_t *regex, const char *line,
                        const char *replacement)
{
    const char *cursor = line;
    int after_match = 0;

    for (;;) {
        regmatch_t match;
        int code = regexec(regex, cursor, 1, &match,
                           cursor == line ? 0 : REG_NOTBOL);
        if (code == REG_NOMATCH)
            return fputs(cursor, output) != EOF;
        if (code != 0) {
            regex_error(code, regex);
            return -1;
        }

        size_t start = (size_t)match.rm_so;
        size_t end = (size_t)match.rm_eo;
        if (fwrite(cursor, 1, start, output) != start)
            return 0;
        if ((!after_match || start != 0 || start != end) &&
            fputs(replacement, output) == EOF)
            return 0;

        cursor += end;
        after_match = start != end;
        if (!after_match) {
            if (*cursor == '\0')
                return 1;
            if (fputc((unsigned char)*cursor++, output) == EOF)
                return 0;
        }
    }
}

int process_lines(FILE *input, FILE *output, const regex_t *regex,
                  const char *replacement)
{
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    int ok = 1;

    while ((length = getline(&line, &capacity, input)) >= 0) {
        if (memchr(line, '\0', (size_t)length) != NULL) {
            fprintf(stderr, "Входной файл содержит нулевой байт\n");
            ok = 0;
            break;
        }

        int newline = line[length - 1] == '\n';
        if (newline)
            line[length - 1] = '\0';

        int written;
        if (replacement != NULL) {
            written = replace_line(output, regex, line, replacement);
            if (written < 0) {
                ok = 0;
                break;
            }
        } else {
            int code = regexec(regex, line, 0, NULL, 0);
            if (code == 0)
                continue;
            if (code != REG_NOMATCH) {
                ok = regex_error(code, regex);
                break;
            }
            written = fputs(line, output) != EOF;
        }

        if (!written || (newline && fputc('\n', output) == EOF)) {
            perror("Ошибка записи");
            ok = 0;
            break;
        }
    }

    if (ok && !feof(input)) {
        perror("Ошибка чтения");
        ok = 0;
    }
    free(line);
    return ok;
}
