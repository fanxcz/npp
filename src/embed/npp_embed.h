#ifndef NPP_EMBED_H
#define NPP_EMBED_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NppEmbed NppEmbed;

typedef enum { NPP_VOID = 0, NPP_I64 = 1, NPP_F64 = 2, NPP_BOOL = 3, NPP_STR = 4 } NppValueKind;

typedef struct {
    int kind;
    long long i;
    double f;
    const char* s;
} NppValue;

typedef NppValue (*NppNativeFn)(NppValue* args, int argc, void* user);

NppEmbed* npp_embed_new(void);
void npp_embed_free(NppEmbed* vm);

int npp_embed_load(NppEmbed* vm, const char* source);
int npp_embed_reload(NppEmbed* vm, const char* source);
int npp_embed_call(NppEmbed* vm, const char* name, NppValue* args, int argc, NppValue* out);

void npp_embed_register(NppEmbed* vm, const char* name, NppNativeFn fn, void* user);
void npp_embed_set_budget(NppEmbed* vm, unsigned long long steps);
unsigned long long npp_embed_steps(const NppEmbed* vm);
const char* npp_embed_error(const NppEmbed* vm);

#ifdef __cplusplus
}
#endif

#endif
