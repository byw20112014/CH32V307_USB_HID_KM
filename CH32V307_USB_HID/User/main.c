/********************************** (C) COPYRIGHT *******************************
 * File Name          : main.c
 * Description        : CH32V307 USBFS composite keyboard + mouse demo.
 *
 * Hardware : CH32V307-R1-1v0 + WCH-Link + four keys on PA0~PA3
 * USB port : USBFS Type-C port (PA11/PA12), not the WCH-Link USB port
 *
 * KEY1  PA0 -> GND : type "Hello CH32V307 HID!" + Enter
 * KEY2  PA1 -> GND : move the mouse right 30 px, then send a zero report
 * KEY3  PA2 -> GND : mouse left click
 * KEY4  PA3 -> GND : mouse right click
 *******************************************************************************/

#include "ch32v30x_usbfs_device.h"
#include "usbd_composite_km.h"

/*********************************************************************
 * @fn      main
 *
 * @brief   Main program.
 *
 * @return  none
 */
int main( void )
{
    SystemCoreClockUpdate( );
    NVIC_PriorityGroupConfig( NVIC_PriorityGroup_2 );
    Delay_Init( );

    /* PA0~PA3 pull-up input + TIM2 10 ms time base (ISR only sets flags) */
    KM_App_Init( );

    /* USBFS device clock and controller init (PA11/PA12) */
    USBFS_RCC_Init( );
    USBFS_Device_Init( ENABLE );

    while( 1 )
    {
        /* non-blocking keyboard / mouse state machines, about 1 ms per loop */
        KM_App_Task( );
        Delay_Ms( 1 );
    }
}