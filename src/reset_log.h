// reset_log.h — yeniden başlama nedeni (madde 37, 2026-12-10)
#pragma once
#include "rstlog.h"

// setup() içinde, settingsLoad()'dan sonra BİR KEZ çağrılır (dahili yığınlı
// loopTask): esp_reset_reason() okunur, seri loga basılır, NVS'teki son 5
// açılış listesine eklenir. Başka görevden çağrılmaz.
void resetLogBoot();
int  resetReasonNow();               // bu açılışın nedeni (esp_reset_reason_t)
void resetLogCopy(RrLog &out);       // RAM kopyası (NVS'e dokunmaz; her görevden)
