/********************************** (C) COPYRIGHT *******************************
 * File Name          : usbd_km_app.c
 * Description        : CH32V307 USBFS composite keyboard + mouse application.
 *
 *   KEY1  PB12 : type "Hello CH32V307 HID!" and press Enter
 *   KEY2  PB13 : move the mouse right/down/left/up in a 100 px square
 *   KEY3  PB14 : mouse left click
 *   KEY4  PB15 : mouse right click
 *
 * The USB device stack (ch32v30x_usbfs_device.c / usbd_desc.c) is the official
 * WCH CH32V307 USBFS CompositeKM example. Endpoint 1 IN carries the 8-byte
 * boot keyboard report, endpoint 2 IN carries the 4-byte mouse report.
 *******************************************************************************/

/*******************************************************************************/
/* Header Files */
#include "ch32v30x_usbfs_device.h"
#include "usbd_composite_km.h"

/*******************************************************************************/
/* Variable Definition */
volatile uint8_t  KB_LED_Last_Status = 0x00;
volatile uint8_t  KB_LED_Cur_Status  = 0x00;

/* Debounce state for KEY1~KEY4 (bit0=PB12 ... bit3=PB15, 1 = pressed) */
static uint8_t  Key_Stable = 0x00;
static uint8_t  Key_Count[ 4 ] = { 0 };

/*********************************************************************
 * @fn      AsciiToHid
 *
 * @brief   Translate one ASCII character to USB HID keyboard usage code.
 *
 * @param   c        - ASCII character
 *          modifier - returns modifier byte (bit1 = Left Shift)
 *          keycode  - returns HID usage code
 *
 * @return  1 if the character is supported, 0 otherwise.
 */
static uint8_t AsciiToHid( char c, uint8_t *modifier, uint8_t *keycode )
{
    *modifier = 0x00;
    *keycode  = 0x00;

    if( ( c >= 'a' ) && ( c <= 'z' ) )
    {
        *keycode = (uint8_t)( 0x04 + ( c - 'a' ) );
        return 1;
    }
    if( ( c >= 'A' ) && ( c <= 'Z' ) )
    {
        *modifier = 0x02;                                   /* Left Shift */
        *keycode  = (uint8_t)( 0x04 + ( c - 'A' ) );
        return 1;
    }
    if( ( c >= '1' ) && ( c <= '9' ) )
    {
        *keycode = (uint8_t)( 0x1E + ( c - '1' ) );
        return 1;
    }
    if( c == '0' )
    {
        *keycode = 0x27;
        return 1;
    }

    switch( c )
    {
        case ' ':  *keycode = 0x2C; return 1;
        case '\n':
        case '\r': *keycode = 0x28; return 1;               /* Enter */
        case '\t': *keycode = 0x2B; return 1;
        case '\b': *keycode = 0x2A; return 1;

        case '-':  *keycode = 0x2D; return 1;
        case '=':  *keycode = 0x2E; return 1;
        case '[':  *keycode = 0x2F; return 1;
        case ']':  *keycode = 0x30; return 1;
        case '\\': *keycode = 0x31; return 1;
        case ';':  *keycode = 0x33; return 1;
        case '\'': *keycode = 0x34; return 1;
        case '`':  *keycode = 0x35; return 1;
        case ',':  *keycode = 0x36; return 1;
        case '.':  *keycode = 0x37; return 1;
        case '/':  *keycode = 0x38; return 1;

        /* Shifted symbols: Left Shift + base key */
        case '!':  *modifier = 0x02; *keycode = 0x1E; return 1;
        case '@':  *modifier = 0x02; *keycode = 0x1F; return 1;
        case '#':  *modifier = 0x02; *keycode = 0x20; return 1;
        case '$':  *modifier = 0x02; *keycode = 0x21; return 1;
        case '%':  *modifier = 0x02; *keycode = 0x22; return 1;
        case '^':  *modifier = 0x02; *keycode = 0x23; return 1;
        case '&':  *modifier = 0x02; *keycode = 0x24; return 1;
        case '*':  *modifier = 0x02; *keycode = 0x25; return 1;
        case '(':  *modifier = 0x02; *keycode = 0x26; return 1;
        case ')':  *modifier = 0x02; *keycode = 0x27; return 1;
        case '_':  *modifier = 0x02; *keycode = 0x2D; return 1;
        case '+':  *modifier = 0x02; *keycode = 0x2E; return 1;
        case '{':  *modifier = 0x02; *keycode = 0x2F; return 1;
        case '}':  *modifier = 0x02; *keycode = 0x30; return 1;
        case '|':  *modifier = 0x02; *keycode = 0x31; return 1;
        case ':':  *modifier = 0x02; *keycode = 0x33; return 1;
        case '"':  *modifier = 0x02; *keycode = 0x34; return 1;
        case '~':  *modifier = 0x02; *keycode = 0x35; return 1;
        case '<':  *modifier = 0x02; *keycode = 0x36; return 1;
        case '>':  *modifier = 0x02; *keycode = 0x37; return 1;
        case '?':  *modifier = 0x02; *keycode = 0x38; return 1;

        default:   return 0;
    }
}

/*********************************************************************
 * @fn      KM_App_Init
 *
 * @brief   Initialize PB12~PB15 as input pull-up for KEY1~KEY4.
 *
 * @return  none
 */
void KM_App_Init( void )
{
    GPIO_InitTypeDef GPIO_InitStructure = { 0 };

    RCC_APB2PeriphClockCmd( RCC_APB2Periph_GPIOB, ENABLE );

    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14 | GPIO_Pin_15;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init( GPIOB, &GPIO_InitStructure );
}

/*********************************************************************
 * @fn      KM_KeyScan
 *
 * @brief   Scan KEY1~KEY4, call once per millisecond. A key event is
 *          generated once when a key has been stably pressed for 20 ms.
 *
 * @return  bit mask of KEY1_EVENT~KEY4_EVENT
 */
uint8_t KM_KeyScan( void )
{
    uint8_t events = 0x00;
    uint8_t raw_pressed, bit, i;
    uint16_t idr = GPIO_ReadInputData( GPIOB );

    /* PB12~PB15, pressed = low level */
    raw_pressed = (uint8_t)( ( ~( idr >> 12 ) ) & 0x0F );

    for( i = 0; i < 4; i++ )
    {
        bit = (uint8_t)( 1 << i );
        if( ( raw_pressed & bit ) != ( Key_Stable & bit ) )
        {
            if( ++Key_Count[ i ] >= KEY_DEBOUNCE_MS )
            {
                Key_Count[ i ] = 0;
                Key_Stable ^= bit;
                if( Key_Stable & bit )
                {
                    events |= bit;                          /* pressed edge */
                }
            }
        }
        else
        {
            Key_Count[ i ] = 0;
        }
    }

    return events;
}

/*********************************************************************
 * @fn      USBD_KB_SendKey
 *
 * @brief   Send one key press report on EP1, then a release report.
 *
 * @param   modifier - modifier byte, 0x02 = Left Shift
 *          keycode  - HID usage code, 0x28 = Enter
 *
 * @return  none
 */
void USBD_KB_SendKey( uint8_t modifier, uint8_t keycode )
{
    uint8_t  report[ 8 ] = { 0x00 };
    uint16_t guard;

    report[ 0 ] = modifier;
    report[ 2 ] = keycode;

    for( guard = 0; guard < 200; guard++ )
    {
        if( USBFS_Endp_DataUp( DEF_UEP1, report, sizeof( report ), DEF_UEP_CPY_LOAD ) == READY )
        {
            break;
        }
        Delay_Ms( 1 );
    }
    Delay_Ms( 15 );

    memset( report, 0x00, sizeof( report ) );
    for( guard = 0; guard < 200; guard++ )
    {
        if( USBFS_Endp_DataUp( DEF_UEP1, report, sizeof( report ), DEF_UEP_CPY_LOAD ) == READY )
        {
            break;
        }
        Delay_Ms( 1 );
    }
    Delay_Ms( 12 );
}

/*********************************************************************
 * @fn      USBD_KB_SendString
 *
 * @brief   Type a string as a USB keyboard. '\n' or '\r' sends Enter.
 *
 * @param   str - null terminated string
 *
 * @return  number of characters sent
 */
uint8_t USBD_KB_SendString( const char *str )
{
    uint8_t modifier, keycode;
    uint8_t sent = 0;

    if( str == NULL )
    {
        return 0;
    }

    while( *str != '\0' )
    {
        if( *str == '\r' )
        {
            str++;
            if( *str == '\n' )
            {
                str++;
            }
            USBD_KB_SendKey( 0x00, 0x28 );
            sent++;
            continue;
        }

        if( AsciiToHid( *str, &modifier, &keycode ) )
        {
            USBD_KB_SendKey( modifier, keycode );
            sent++;
        }
        str++;
    }

    return sent;
}

/*********************************************************************
 * @fn      USBD_MS_Send
 *
 * @brief   Send one 4-byte mouse report on EP2.
 *
 * @param   buttons - bit0 left button, bit1 right button
 *          x, y    - relative movement, -127 ~ 127
 *          wheel   - wheel delta
 *
 * @return  1 on success, 0 on timeout
 */
uint8_t USBD_MS_Send( uint8_t buttons, int8_t x, int8_t y, int8_t wheel )
{
    uint8_t  report[ 4 ];
    uint16_t guard;

    report[ 0 ] = buttons;
    report[ 1 ] = (uint8_t)x;
    report[ 2 ] = (uint8_t)y;
    report[ 3 ] = (uint8_t)wheel;

    for( guard = 0; guard < 200; guard++ )
    {
        if( USBFS_Endp_DataUp( DEF_UEP2, report, sizeof( report ), DEF_UEP_CPY_LOAD ) == READY )
        {
            return 1;
        }
        Delay_Ms( 1 );
    }
    return 0;
}

/*********************************************************************
 * @fn      USBD_MS_DemoMove
 *
 * @brief   Move the mouse in a 100 px square (40 reports x 10 px) and
 *          return to the starting point. Total time about 0.8 s.
 *
 * @return  none
 */
void USBD_MS_DemoMove( void )
{
    uint8_t i;

    for( i = 0; i < 10; i++ )                       /* right 100 px */
    {
        USBD_MS_Send( 0x00, 10, 0, 0 );
        Delay_Ms( 15 );
    }
    for( i = 0; i < 10; i++ )                       /* down 100 px */
    {
        USBD_MS_Send( 0x00, 0, 10, 0 );
        Delay_Ms( 15 );
    }
    for( i = 0; i < 10; i++ )                       /* left 100 px */
    {
        USBD_MS_Send( 0x00, -10, 0, 0 );
        Delay_Ms( 15 );
    }
    for( i = 0; i < 10; i++ )                       /* up 100 px */
    {
        USBD_MS_Send( 0x00, 0, -10, 0 );
        Delay_Ms( 15 );
    }

    USBD_MS_Send( 0x00, 0, 0, 0 );                  /* zero report to stop */
    Delay_Ms( 20 );
}

/*********************************************************************
 * @fn      USBD_MS_Click
 *
 * @brief   Press a mouse button, hold about 80 ms, then release.
 *
 * @param   button - MOUSE_BTN_LEFT or MOUSE_BTN_RIGHT
 *
 * @return  none
 */
void USBD_MS_Click( uint8_t button )
{
    USBD_MS_Send( button, 0, 0, 0 );
    Delay_Ms( 80 );
    USBD_MS_Send( 0x00, 0, 0, 0 );
    Delay_Ms( 30 );
}

/*********************************************************************
 * @fn      MCU_Sleep_Wakeup_Operate
 *
 * @brief   Called by the USBFS interrupt when the host has suspended the
 *          bus and remote wakeup is enabled. This demo does not enter
 *          STOP mode, the USBFS controller keeps its state and resumes
 *          automatically when the host wakes the bus again.
 *
 * @return  none
 */
void MCU_Sleep_Wakeup_Operate( void )
{
    /* Intentionally left empty: no low-power STOP mode in this demo. */
}