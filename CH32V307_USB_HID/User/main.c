/********************************** (C) COPYRIGHT *******************************
 * File Name          : main.c
 * Description        : CH32V307 USBFS composite keyboard + mouse demo.
 *
 * Hardware : CH32V307-R1-1v0 + WCH-Link + four keys on PB12~PB15
 * USB port : USBFS Type-C port (PA11/PA12), not the WCH-Link USB port
 *
 * KEY1  PB12 -> GND : type "Hello CH32V307 HID!" + Enter
 * KEY2  PB13 -> GND : move the mouse in a 100 px square
 * KEY3  PB14 -> GND : mouse left click
 * KEY4  PB15 -> GND : mouse right click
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
    uint8_t events;

    SystemCoreClockUpdate( );
    NVIC_PriorityGroupConfig( NVIC_PriorityGroup_2 );
    Delay_Init( );

    /* KEY1~KEY4: PB12~PB15 input pull-up, active low */
    KM_App_Init( );

    /* USBFS device clock and controller init (PA11/PA12) */
    USBFS_RCC_Init( );
    USBFS_Device_Init( ENABLE );

    while( 1 )
    {
        if( USBFS_DevEnumStatus )
        {
            events = KM_KeyScan( );

            if( events & KEY1_EVENT )
            {
                USBD_KB_SendString( KEY1_DEMO_TEXT );
            }
            if( events & KEY2_EVENT )
            {
                USBD_MS_DemoMove( );
            }
            if( events & KEY3_EVENT )
            {
                USBD_MS_Click( MOUSE_BTN_LEFT );
            }
            if( events & KEY4_EVENT )
            {
                USBD_MS_Click( MOUSE_BTN_RIGHT );
            }
        }

        Delay_Ms( 1 );
    }
}