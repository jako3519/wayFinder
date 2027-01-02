#include "bike_theme.h"

static bool g_saving;

void bike_theme_set_saving(bool saving)
{
    g_saving = saving;
}

bool bike_theme_saving(void)
{
    return g_saving;
}
