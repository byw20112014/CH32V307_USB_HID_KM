/********************************** (C) COPYRIGHT *******************************
 * File Name          : usbd_composite_km.h
 * Description        : CH32V307 USBFS composite keyboard + mouse application.
 *
 * KEY1 (PA0 -> GND) : type the demo string, then press Enter
 * KEY2 (PA1 -> GND) : move the mouse right 30 px, then send a zero report
 * KEY3 (PA2 -> GND) : mouse left click
 * KEY4 (PA3 -> GND) : mouse right click
 *
 * Pin config: PA0~PA3 internal pull-up input, pressed = low level.
 * KEY1..KEY4 are scanned by TIM2 every 10 ms; the timer ISR only updates
 * debounce state and sets event bits, USB reports are sent from the main loop.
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
#define KEY_DEBOUNCE_SAMPLES     2                  /* 2 x 10 ms = 20 ms stable */

#define KEY1_EVENT               0x01               /* PA0 */
#define KEY2_EVENT               0x02               /* PA1 */
#define KEY3_EVENT               0x04               /* PA2 */
#define KEY4_EVENT               0x08               /* PA3 */

#define KEY1_DEMO_TEXT           "Hello CH32V307 HID!\n"

#define MOUSE_BTN_LEFT           0x01
#define MOUSE_BTN_RIGHT          0x02
#define MOUSE_MOVE_STEP          30                 /* PA1: right 30 px */

/*******************************************************************************/
/* Global Variable Declaration */
extern volatile uint8_t  KB_LED_Last_Status;
extern volatile uint8_t  KB_LED_Cur_Status;

/* Endpoint idle flags: 1 = the previous IN report has been taken by the host.
 * Set by USBFS_IRQHandler when the IN transfer of EP1 / EP2 completes,
 * cleared when a new report is loaded into the endpoint. */
extern volatile uint8_t  KM_EP1_Idle;
extern volatile uint8_t  KM_EP2_Idle;

/* Key event bits, written by the TIM2 10 ms ISR, consumed by the main loop. */
extern volatile uint8_t  KM_KeyEvents;

/*******************************************************************************/
/* Function Declaration */
extern void KM_App_Init( void );
extern void KM_KeyPoll_10ms( void );
extern void KM_App_Task( void );
extern void KM_App_Reset( void );
extern void MCU_Sleep_Wakeup_Operate( void );

#endif /* __USBD_COMPOSITE_KM_H */