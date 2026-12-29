#pragma once
typedef struct { char version[32]; char padding[224]; } esp_app_desc_t;       // same size as the real one
const esp_app_desc_t* esp_app_get_description(void);
