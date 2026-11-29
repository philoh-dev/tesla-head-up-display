#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16
#define LV_USE_OS LV_OS_NONE
// Match the firmware heap allocator: transformed Perspective layers exceed
// LVGL's default 64 KiB built-in pool.
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB

#define LV_FONT_MONTSERRAT_14 0
#define LV_FONT_MONTSERRAT_18 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_48 0
#define LV_FONT_DEFAULT &lv_font_montserrat_24

#define LV_USE_LOG 0
#define LV_USE_SYSMON 0

#endif
