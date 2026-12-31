// Modified in 2026 for an unofficial version, see NOTICE
/*
 Copyright (C) 2024  Greg Smith

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
 
*/


#ifndef _MAIN_H
#define _MAIN_H

#include "sdkconfig.h"

#ifdef __cplusplus
extern "C" {
#endif


// for debug only, must be commented out for normal builds
//#define ENABLE_BT_DEBUG_LOG
//#define ENABLE_USB_DEBUG_LOG
//#define ENABLE_MIDI_DEBUG_LOG


#define I2C_MASTER_NUM_1                0          
#define I2C_MASTER_NUM_2                1          

extern SemaphoreHandle_t I2CMutex_1;
extern SemaphoreHandle_t I2CMutex_2;

#if CONFIG_BOARD_AXS15231B
#if CONFIG_BOARD_WS349
    #define I2C_MASTER_1_SCL_IO GPIO_NUM_18
    #define I2C_MASTER_1_SDA_IO GPIO_NUM_17
    #define I2C_MASTER_2_SCL_IO GPIO_NUM_48
    #define I2C_MASTER_2_SDA_IO GPIO_NUM_47
    #define EXTERNAL_IO_EXPANDER_BUS I2C_MASTER_NUM_1
    #define EXTERNAL_IO_EXPANDER_MUTEX I2CMutex_1
    #define UART_RX_PIN GPIO_NUM_44
    #define UART_TX_PIN GPIO_NUM_43
#elif CONFIG_BOARD_WS35B
    #define I2C_MASTER_1_SCL_IO GPIO_NUM_7
    #define I2C_MASTER_1_SDA_IO GPIO_NUM_8
    #define I2C_MASTER_2_SCL_IO -1
    #define I2C_MASTER_2_SDA_IO -1
    #define EXTERNAL_IO_EXPANDER_BUS I2C_MASTER_NUM_1
    #define EXTERNAL_IO_EXPANDER_MUTEX I2CMutex_1
    #define UART_RX_PIN GPIO_NUM_44
    #define UART_TX_PIN GPIO_NUM_43
#else
    #define I2C_MASTER_1_SCL_IO GPIO_NUM_8
    #define I2C_MASTER_1_SDA_IO GPIO_NUM_4
    #define I2C_MASTER_2_SCL_IO GPIO_NUM_17
    #define I2C_MASTER_2_SDA_IO GPIO_NUM_18
    #define EXTERNAL_IO_EXPANDER_BUS I2C_MASTER_NUM_2
    #define EXTERNAL_IO_EXPANDER_MUTEX I2CMutex_2
    #define UART_RX_PIN GPIO_NUM_16
    #define UART_TX_PIN GPIO_NUM_46
#endif
#if CONFIG_BOARD_WS35B || CONFIG_BOARD_JC3248W535
    // Direct momentary switches in TonexOneController connector order.
    #define DIRECT_GPIO_SWITCHES 4
#if CONFIG_BOARD_WS35B
    #define FOOTSWITCH_1 GPIO_NUM_38
    #define FOOTSWITCH_2 GPIO_NUM_39
    #define FOOTSWITCH_3 GPIO_NUM_40
    #define FOOTSWITCH_4 GPIO_NUM_41
#else
    #define FOOTSWITCH_1 GPIO_NUM_5
    #define FOOTSWITCH_2 GPIO_NUM_6
    #define FOOTSWITCH_3 GPIO_NUM_7
    #define FOOTSWITCH_4 GPIO_NUM_15
#endif
#else
    #define FOOTSWITCH_1 -1
    #define FOOTSWITCH_2 -1
    #define FOOTSWITCH_3 -1
    #define FOOTSWITCH_4 -1
#endif
    #define FOOTSWITCH_5 -1
    #define FOOTSWITCH_6 -1
    #define FOOTSWITCH_7 -1
    #define FOOTSWITCH_8 -1
#else
    // I2C bus 1
    #define I2C_MASTER_1_SCL_IO  GPIO_NUM_9       
    #define I2C_MASTER_1_SDA_IO  GPIO_NUM_8       

    // I2C bus 2
    #define I2C_MASTER_2_SCL_IO  -1
    #define I2C_MASTER_2_SDA_IO  -1

    #define EXTERNAL_IO_EXPANDER_BUS       I2C_MASTER_NUM_1
    #define EXTERNAL_IO_EXPANDER_MUTEX     I2CMutex_1 

    // IO expander
    #define FOOTSWITCH_1		IO_EXPANDER_PIN_1
    #define TOUCH_RESET 		IO_EXPANDER_PIN_2
    #define FOOTSWITCH_2		IO_EXPANDER_PIN_6

    // these unsupported
    #define FOOTSWITCH_3		-1
    #define FOOTSWITCH_4		-1
    #define FOOTSWITCH_5		-1
    #define FOOTSWITCH_6		-1
    #define FOOTSWITCH_7		-1
    #define FOOTSWITCH_8		-1

    // Micro pins
    #define TOUCH_INT           GPIO_NUM_4    // touch panel interrupt

    // Midi: RS485 port 
    #define UART_RX_PIN         GPIO_NUM_43
    #define UART_TX_PIN         GPIO_NUM_44 

    // Midi on Waveshare 7" using RS485 port (dev only)
    //#define UART_RX_PIN       GPIO_NUM_15 
    //#define UART_TX_PIN       GPIO_NUM_16 

    // Midi: ADC port on 4.3 dev board (dev only)
    //#define UART_RX_PIN         GPIO_NUM_6
    //#define UART_TX_PIN         -1

    // leds

    // LCD pins
    #define DISPLAY_PIN_NUM_BK_LIGHT       -1
    #define DISPLAY_PIN_NUM_HSYNC          46
    #define DISPLAY_PIN_NUM_VSYNC          3
    #define DISPLAY_PIN_NUM_DE             5
    #define DISPLAY_PIN_NUM_PCLK           7
    #define DISPLAY_PIN_NUM_DATA0          14 // B3
    #define DISPLAY_PIN_NUM_DATA1          38 // B4
    #define DISPLAY_PIN_NUM_DATA2          18 // B5
    #define DISPLAY_PIN_NUM_DATA3          17 // B6
    #define DISPLAY_PIN_NUM_DATA4          10 // B7
    #define DISPLAY_PIN_NUM_DATA5          39 // G2
    #define DISPLAY_PIN_NUM_DATA6          0 // G3
    #define DISPLAY_PIN_NUM_DATA7          45 // G4
    #define DISPLAY_PIN_NUM_DATA8          48 // G5
    #define DISPLAY_PIN_NUM_DATA9          47 // G6
    #define DISPLAY_PIN_NUM_DATA10         21 // G7
    #define DISPLAY_PIN_NUM_DATA11         1  // R3
    #define DISPLAY_PIN_NUM_DATA12         2  // R4
    #define DISPLAY_PIN_NUM_DATA13         42 // R5
    #define DISPLAY_PIN_NUM_DATA14         41 // R6
    #define DISPLAY_PIN_NUM_DATA15         40 // R7
    #define DISPLAY_PIN_NUM_DISP_EN        -1



#endif

esp_err_t i2c_master_reset(void);


// debug logging 
#if defined ENABLE_BT_DEBUG_LOG
    #define DEBUG_LOG_BT(x)    UI_SetDebugText(x)
#else
    // do nothing
    #define DEBUG_LOG_BT(x)    
#endif

#if defined ENABLE_USB_DEBUG_LOG
    #define DEBUG_LOG_USB(x)    UI_SetDebugText(x)
#else
    // do nothing
    #define DEBUG_LOG_USB(x)    
#endif


#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
