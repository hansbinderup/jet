#define MICROJET_IMPLEMENTATION   /* in exactly one .c file */
#include "microjet.h"

#include <regex.h>
#include <stdio.h>
#include <string.h>

static size_t read_file(const char* path, char* text, size_t size) {   /* on a device, the rule arrives over the air */
    FILE* f = fopen(path, "rb");
    size_t n = f ? fread(text, 1, size - 1, f) : 0;
    if (f) fclose(f);
    text[n] = '\0';
    return n;
}

/* Copies the next JSON string from *p into out. Use your JSON library instead if you have one. */
static void next_string(const char** p, char* out, size_t size) {
    size_t n = 0;
    const char* s = strchr(*p, '"') + 1;
    for (; *s != '"'; ++s) {
        if (*s == '\\') ++s;
        if (n + 1 < size) out[n++] = *s;
    }
    out[n] = '\0';
    *p = s + 1;
}

/* matches(text, regex): the arguments arrive as a JSON array, the result goes back as JSON. */
static int matches(void* user, const char* args, size_t len, char* result, size_t size) {
    char text[128], pattern[128];
    regex_t re;
    int found;
    (void)user;
    (void)len;
    next_string(&args, text, sizeof text);
    next_string(&args, pattern, sizeof pattern);
    if (regcomp(&re, pattern, REG_EXTENDED | REG_NOSUB) != 0) {
        snprintf(result, size, "bad pattern");
        return 1; /* nonzero fails the evaluation, with result as the message */
    }
    found = regexec(&re, text, 0, NULL, 0) == 0;
    regfree(&re);
    snprintf(result, size, "%s", found ? "true" : "false");
    return 0;
}

static unsigned char buf[8192];
static char text[2048];

int main(void) {
    /* Signatures are checked when the rule loads: a mismatch is a load error. */
    static const microjet_function functions[] = {{"matches", "string, string -> bool", matches, NULL}};
    microjet_program prog;
    microjet_problem problem;
    char out[128];
    const char* ok = "{\"email\": \" Ada@Example.com \", \"username\": \"ada_l\"}";
    const char* bad = "{\"email\": \"ada@example\", \"username\": \"Ada L\"}";
    size_t len = read_file("signup.jet.json", text, sizeof text);
    if (microjet_load_json_with(&prog, text, len, functions, 1, buf, sizeof buf, &problem) != MICROJET_OK) return 1;

    microjet_evaluate_json(&prog, ok, strlen(ok), out, sizeof out);
    puts(out); /* {"valid":true,"email_ok":true,"username_ok":true} */
    microjet_evaluate_json(&prog, bad, strlen(bad), out, sizeof out);
    puts(out); /* {"valid":false,"email_ok":false,"username_ok":false} */
    return 0;
}
