#pragma once

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// Validation/parsing shared by profile config and mc_launch.
// Per-profile extra JVM options are a short whitespace-separated token list.
#define TESSEL_JVM_ARGS_MAX 64
#define TESSEL_JVM_ARGS_MAX_TOKENS 8

inline bool tessel_jvm_arg_reserved(const char *tok) {
    if (!tok || !tok[0]) return false;
    struct Prefix { const char *p; bool exact; };
    static const Prefix blocked[] = {
        {"-Xmx", false}, {"-Xms", false}, {"-Xmn", false},
        {"-Xbootclasspath", false},
        {"-XX:MaxHeapSize", false}, {"-XX:MinHeapSize", false},
        {"-XX:InitialHeapSize", false}, {"-XX:MaxRAM", false},
        {"-XX:MinRAM", false}, {"-XX:InitialRAM", false},
        {"-XX:MaxDirectMemorySize", false},
        {"-Djava.class.path", false}, {"-Djava.library.path", false},
        {"-Dos.name", false}, {"-Djna.", false}, {"-Dorg.lwjgl.", false},
        {"-Dio.netty.native.workdir", false}, {"-Dminecraft.launcher", false},
        {"-cp", true}, {"-classpath", true}, {"--class-path", true},
        {"-p", true}, {"--module-path", true}, {"-m", true},
        {"--module", true}, {"--patch-module", false},
        {"--enable-native-access", false}, {"--add-exports", false},
        {"--sun-misc-unsafe-memory-access", false},
    };
    for (size_t i = 0; i < sizeof(blocked) / sizeof(blocked[0]); i++) {
        size_t n = strlen(blocked[i].p);
        if (blocked[i].exact) {
            if (strcmp(tok, blocked[i].p) == 0) return true;
        } else if (strncmp(tok, blocked[i].p, n) == 0) {
            return true;
        }
    }
    return false;
}

inline bool tessel_jvm_args_parse(const char *s, std::vector<std::string> *out,
                                  char *err, size_t err_sz) {
    if (out) out->clear();
    if (!s) return true;
    size_t len = strlen(s);
    if (len >= TESSEL_JVM_ARGS_MAX) {
        if (err && err_sz) snprintf(err, err_sz, "too long (max %d characters)",
                                    TESSEL_JVM_ARGS_MAX - 1);
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c > 0x7e || c == '|') {
            if (err && err_sz) snprintf(err, err_sz, "invalid character");
            return false;
        }
    }
    int ntokens = 0;
    size_t i = 0;
    while (i < len) {
        while (i < len && (s[i] == ' ' || s[i] == '\t')) i++;
        if (i >= len) break;
        size_t start = i;
        while (i < len && s[i] != ' ' && s[i] != '\t') i++;
        size_t n = i - start;
        if (n < 2 || s[start] != '-') {
            if (err && err_sz) snprintf(err, err_sz, "each option must start with '-'");
            return false;
        }
        char tok[256];
        if (n >= sizeof(tok)) {
            if (err && err_sz) snprintf(err, err_sz, "option too long");
            return false;
        }
        memcpy(tok, s + start, n);
        tok[n] = '\0';
        if (tessel_jvm_arg_reserved(tok)) {
            if (err && err_sz) snprintf(err, err_sz, "reserved option: %.40s", tok);
            return false;
        }
        if (++ntokens > TESSEL_JVM_ARGS_MAX_TOKENS) {
            if (err && err_sz) snprintf(err, err_sz, "too many options (max %d)",
                                        TESSEL_JVM_ARGS_MAX_TOKENS);
            return false;
        }
        if (out) out->push_back(std::string(tok, n));
    }
    return true;
}
