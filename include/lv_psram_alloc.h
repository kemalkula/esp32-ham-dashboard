// lv_psram_alloc.h — lv_conf.h LVGL_OBJ_IN_PSRAM 1 iken LVGL ayırıcısı.
// Önce PSRAM, yoksa dahili RAM. heap_caps_free/realloc iki yığını da tanır.
#pragma once
#include <stddef.h>
#include <esp_heap_caps.h>

static inline void *lvPsramMalloc(size_t n) {
    void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
static inline void lvPsramFree(void *p) { heap_caps_free(p); }
static inline void *lvPsramRealloc(void *p, size_t n) {
    if (!n) { heap_caps_free(p); return NULL; }   // realloc(p, 0) iki kez serbest bırakmasın
    void *r = heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return r ? r : heap_caps_realloc(p, n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
