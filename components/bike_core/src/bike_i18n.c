#include "bike_i18n.h"

#include <stddef.h>

extern const char *const bike_strings_da[STR_COUNT];
extern const char *const bike_strings_en[STR_COUNT];

static uint8_t g_lang = BIKE_LANG_DA;

void bike_i18n_set(uint8_t lang)
{
    g_lang = lang == BIKE_LANG_EN ? BIKE_LANG_EN : BIKE_LANG_DA;
}

uint8_t bike_i18n_lang(void)
{
    return g_lang;
}

const char *bike_tr(bike_str_id_t id)
{
    const char *const *table = g_lang == BIKE_LANG_EN ? bike_strings_en : bike_strings_da;
    if ((int)id < 0 || id >= STR_COUNT || table[id] == NULL) {
        return "";
    }
    return table[id];
}
