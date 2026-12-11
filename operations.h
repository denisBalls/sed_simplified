#ifndef OPERATIONS_H
#define OPERATIONS_H 

#include <regex.h>
#include <stdio.h> 

int op_compile(regex_t* compiled_regex, const char* pattern_text);

int op_matches(const regex_t* compiled_regex, const char* input_line);

int op_replace(const regex_t* compiled_regex, const char* input_line, const char* replacement_text, FILE* output_file);

#endif
