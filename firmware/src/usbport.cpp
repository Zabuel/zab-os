#include "usbport.h"

#include <Arduino.h>
#include <driver/periph_ctrl.h>
#include <soc/rtc_cntl_reg.h>

namespace {
constexpr uint32_t LEFT_USB = 0x05B0FF01;
RTC_NOINIT_ATTR uint32_t mark;
}  // namespace

bool restartedOnExit() {
    const bool yes = mark == LEFT_USB;
    mark = 0;
    return yes;
}

void restartFromUsb() {
    mark = LEFT_USB;
    periph_module_reset(PERIPH_USB_MODULE);
    periph_module_disable(PERIPH_USB_MODULE);
    CLEAR_PERI_REG_MASK(RTC_CNTL_USB_CONF_REG,
                        RTC_CNTL_SW_HW_USB_PHY_SEL | RTC_CNTL_SW_USB_PHY_SEL | RTC_CNTL_USB_PAD_ENABLE);
    ESP.restart();
}
