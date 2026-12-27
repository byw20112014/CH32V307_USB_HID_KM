/********************************** (C) COPYRIGHT *******************************
 * File Name          : usbd_composite_km.h
 * Description        : CH32V307 USBFS composite keyboard + mouse application.
 *
 * KEY1 (PB12 -> GND) : type the demo string, then press Enter
 * KEY2 (PB13 -> GND) : move the mouse in a 100 px square and return
 * KEY3 (PB14 -> GND) : mouse left click
 * KEY4 (PB15 -> GND) : mouse right click
 *******************************************************************************/

#ifndef __USBD_COMPOSITE_KM_H
#define __USBD_COMPOSITE_KM_H

/*******************************************************************************/
/* Header Files */
#include "debug.h"
#include "string.h"
#include "usbd_desc.h"

/*******************************************************************************/
/* Demo Configuration */
/* All keys are on-board header pins PB12~PB15, the other side goes to GND,
 * input pull-up is enabled, so a pressed key reads as logic 0. */
#define KEY_DEBOUNCE_MS          20

#define KEY1_EVENT               0x01
#define KEY2_EVENT               0x02
#define KEY3_EVENT               0x04
#define KEY4_EVENT               0x08

#define KEY1_DEMO_TEXT           "Hello CH32V307 HID!\n"

#define MOUSE_BTN_LEFT           0x01
#define MOUSE_BTN_RIGHT          0x02

/*******************************************************************************/
/* Global Variable Declaration */
extern volatile uint8_t  KB_LED_Last_Status;
extern volatile uint8_t  KB_LED_Cur_Status;

/*******************************************************************************/
/* Function Declaration */
extern void KM_App_Init( void );
extern uint8_t KM_KeyScan( void );
extern void USBD_KB_SendKey( uint8_t modifier, uint8_t keycode );
extern uint8_t USBD_KB_SendString( const char *str );
extern uint8_t USBD_MS_Send( uint8_t buttons, int8_t x, int8_t y, int8_t wheel );
extern void USBD_MS_DemoMove( void );
extern void USBD_MS_Click( uint8_t button );
extern void MCU_Sleep_Wakeup_Operate( void );

#endif /* __USBD_COMPOSITE_KM_H */