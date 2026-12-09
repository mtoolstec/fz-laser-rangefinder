#include "lrf_menu.h"
#include "lrf_icons.h"
#include <stddef.h>

static const LrfMenuItem items[LRF_MENU_ITEM_COUNT] = {
    {"Single", &lrf_icon_single, LrfPageSingle},
    {"Scan", &lrf_icon_scan, LrfPageScan},
    {"Height", &lrf_icon_height, LrfPageHeight},
    {"Level", &lrf_icon_level, LrfPageLevel},
    {"About", &lrf_icon_about, LrfPageAbout},
    {"Setup", &lrf_icon_settings, LrfPageSetup},
};

const LrfMenuItem* lrf_menu_item(uint8_t slot) {
    return slot < LRF_MENU_ITEM_COUNT ? &items[slot] : NULL;
}

bool lrf_page_uses_laser(LrfPage page) {
    return page == LrfPageSingle || page == LrfPageScan || page == LrfPageHeight;
}

bool lrf_page_uses_accel(LrfPage page) {
    return page == LrfPageHeight || page == LrfPageLevel;
}
