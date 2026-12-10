#define _XOPEN_SOURCE 700

#include "operations.h"
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char *parse_command(char *command, const char **replacement)
{
    int substitute = command[0] == 's';
    if (substitute)
        ++command;
    if (*command != '/')
        return NULL;

    char *pattern = command + 1;
    char *separator = strchr(pattern, '/');
    if (separator == NULL || separator == pattern)
        return NULL;

    if (substitute) {
        char *end = strchr(separator + 1, '/');
        if (end == NULL || end[1] != '\0')
            return NULL;
        *end = '\0';
        *replacement = separator + 1;
    } else if (strcmp(separator + 1, "d") != 0) {
        return NULL;
    }

    *separator = '\0';
    return pattern;
}

static FILE *open_input(const char *path, struct stat *info)
{
    int fd = open(path, O_RDWR | O_NONBLOCK);
    if (fd < 0) {
        perror(path);
        return NULL;
    }

    FILE *input = NULL;
    if (fstat(fd, info) != 0)
        perror("Ошибка проверки файла");
    else if (!S_ISREG(info->st_mode))
        fprintf(stderr, "%s: нужен обычный файл\n", path);
    else if ((input = fdopen(fd, "r")) == NULL)
        perror("Ошибка открытия файла");

    if (input == NULL)
        close(fd);
    return input;
}

static int edit_file(const char *path, const regex_t *regex,
                     const char *replacement)
{
    struct stat info;
    FILE *input = open_input(path, &info);
    if (input == NULL)
        return 0;

    const char suffix[] = ".sed_simplified.XXXXXX";
    size_t directory = (size_t)(strrchr(path, '/') - path) + 1;
    char *temporary = malloc(directory + sizeof suffix);
    if (temporary == NULL) {
        perror("Ошибка выделения памяти");
        fclose(input);
        return 0;
    }
    memcpy(temporary, path, directory);
    memcpy(temporary + directory, suffix, sizeof suffix);

    int ok = 0;
    int fd = mkstemp(temporary);
    if (fd < 0) {
        perror("Ошибка создания временного файла");
    } else {
        FILE *output = fdopen(fd, "w");
        if (output == NULL) {
            perror("Ошибка открытия временного файла");
            close(fd);
        } else {
            ok = process_lines(input, output, regex, replacement);
            if (ok && fchmod(fd, info.st_mode & 0777) != 0) {
                perror("Ошибка сохранения прав файла");
                ok = 0;
            }
            if (fclose(output) == EOF && ok) {
                perror("Ошибка записи");
                ok = 0;
            }
        }
        if (ok && rename(temporary, path) != 0) {
            perror("Ошибка замены файла");
            ok = 0;
        }
        if (!ok)
            unlink(temporary);
    }

    free(temporary);
    fclose(input);
    return ok;
}

int main(int argc, char **argv)
{
    const char *replacement = NULL;
    char *pattern = argc == 3 ? parse_command(argv[2], &replacement) : NULL;
    if (pattern == NULL) {
        fprintf(stderr, "Использование: %s файл 's/шаблон/замена/' или '/шаблон/d'. Шаблон не может быть пустым.\n",
                argv[0]);
        return 1;
    }

    regex_t regex;
    int code = regcomp(&regex, pattern, REG_EXTENDED);
    if (code != 0) {
        char message[256];
        regerror(code, &regex, message, sizeof message);
        fprintf(stderr, "Ошибка регулярного выражения: %s\n", message);
        return 1;
    }

    char *path = realpath(argv[1], NULL);
    int ok = 0;
    if (path == NULL)
        perror(argv[1]);
    else
        ok = edit_file(path, &regex, replacement);

    free(path);
    regfree(&regex);
    return ok ? 0 : 1;
}
