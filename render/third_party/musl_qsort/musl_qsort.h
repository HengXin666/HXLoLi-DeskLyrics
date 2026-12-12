#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void hxdl_musl_qsort(void *base, size_t nel, size_t width, int (*cmp)(const void *, const void *));
void hxdl_musl_qsort_r(void *base, size_t nel, size_t width, int (*cmp)(const void *, const void *, void *), void *arg);
#ifdef __cplusplus
}
#endif
