#pragma once

#include <stdint.h>
#include <stdbool.h>

bool usb_msc_init();
bool usb_msc_start();
void usb_msc_stop();
void usb_msc_poll();
bool usb_msc_is_active();
