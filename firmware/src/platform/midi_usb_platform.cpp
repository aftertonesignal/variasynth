#include "platform/midi_usb_platform.hpp"

#include "stm32h7xx_hal.h"
#include "tusb.h"

namespace variasynth
{
namespace platform
{

bool InitMidiUsbDevice()
{
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {};
    gpio.Pin               = GPIO_PIN_11 | GPIO_PIN_12;
    gpio.Mode              = GPIO_MODE_AF_PP;
    gpio.Pull              = GPIO_NOPULL;
    gpio.Speed             = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate         = GPIO_AF10_OTG2_FS;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin  = GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);

    HAL_PWREx_EnableUSBVoltageDetector();
    __HAL_RCC_USB_OTG_FS_CLK_ENABLE();

    // libDaisy configures SAI1 DMA streams at priority 0. Keep USB below
    // audio so MIDI and enumeration cannot preempt the render callback.
    HAL_NVIC_SetPriority(OTG_FS_IRQn, 4, 0);

    tud_configure_dwc2_t controller_configuration
        = CFG_TUD_CONFIGURE_DWC2_DEFAULT;
    controller_configuration.vbus_sensing = true;
    if(!tud_configure(
           BOARD_TUD_RHPORT, TUD_CFGID_DWC2, &controller_configuration))
        return false;

    const tusb_rhport_init_t device_configuration = {
        TUSB_ROLE_DEVICE,
        TUSB_SPEED_FULL,
    };
    return tusb_init(BOARD_TUD_RHPORT, &device_configuration);
}

} // namespace platform
} // namespace variasynth

extern "C"
{

void OTG_FS_IRQHandler(void)
{
    tusb_int_handler(BOARD_TUD_RHPORT, true);
}

uint32_t tusb_time_millis_api(void)
{
    return HAL_GetTick();
}

}
