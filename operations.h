#ifndef OPERATIONS_H
#define OPERATIONS_H

#include <regex.h>
#include <stdio.h>

int process_lines(FILE *input, FILE *output, const regex_t *regex,
                  const char *replacement);

#endif
