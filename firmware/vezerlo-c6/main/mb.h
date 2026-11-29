/* Vezérlő – Matter-híd (matter_bridge.cpp), C++ felület az app_main-nek és a konzolnak */
#pragma once
#include <esp_matter.h>

#include "vzt.h"

esp_err_t mb_init(esp_matter::node_t *node); /* aggregator + híd (esp_matter::start előtt) */
extern "C" void mb_started(void);                    /* esp_matter::start után: a tárolt endpointok visszaállítása */
extern "C" esp_err_t mb_attribute_update(uint16_t ep, uint32_t cluster, uint32_t attr, esp_matter_attr_val_t *val);
extern "C" void mb_on_reachable_locked(uint32_t uid32, bool reachable);
extern "C" void mb_list(void);
extern "C" void mb_forget(uint32_t uid32); /* a modul endpointjainak törlése */
