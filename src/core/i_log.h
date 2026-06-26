#ifndef CORE_PORT_I_LOG_H
#define CORE_PORT_I_LOG_H

typedef enum {
    LOG_LEVEL_INFO = 0,
    LOG_LEVEL_WARN = 1,
    LOG_LEVEL_ERROR = 2,
} LogLevel;

typedef struct {
    void* ctx;
    void (*write)(void * ctx, LogLevel level, const char* tag, const char* msg);
} ILog;

#endif
