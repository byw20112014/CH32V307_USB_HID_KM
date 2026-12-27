/********************************** (C) COPYRIGHT *******************************
 * File Name          : usbd_km_app.c
 * Description        : CH32V307 USBFS composite keyboard + mouse application.
 *
 *   KEY1  PA0 -> GND : type "Hello CH32V307 HID!" and press Enter
 *   KEY2  PA1 -> GND : mouse moves right 30 px, then a zero report is sent
 *   KEY3  PA2 -> GND : mouse left click
 *   KEY4  PA3 -> GND : mouse right click
 *
 * Task split:
 *   - TIM2 10 ms interrupt : sample PA0~PA3, debounce (2 samples = 20 ms),
 *                            set event bits in KM_KeyEvents. No USB code here.
 *   - main loop (1 ms)     : KM_App_Task() consumes events and runs a small
 *                            non-blocking state machine for EP1 (keyboard)
 *                            and EP2 (mouse). Each endpoint has its own idle
 *                            flag, set by USBFS_IRQHandler when the host has
 *                            taken the IN packet; a report is only loaded when
 *                            the endpoint is idle, otherwise the event is dropped.
 *
 * Endpoint 1 IN carries the 8-byte boot keyboard report:
 *   [modifier][reserved][key0][key1][key2][key3][key4][key5]
 * Endpoint 2 IN carries the 4-byte mouse report:
 *   [buttons][X][Y][wheel]  (X/Y relative, -127 ~ 127)
 * No Report ID is used because keyboard and mouse live on separate interfaces.
 *******************************************************************************/

/*******************************************************************************/
/* Header Files */
#include "ch32v30x_usbfs_device.h"
#include "usbd_composite_km.h"

/*******************************************************************************/
/* Macro Definition */
#define KM_TX_TIMEOUT_MS         200                /* give up waiting for idle */
#define MS_CLICK_HOLD_MS         60                 /* button pressed time */

/*******************************************************************************/
/* Variable Definition */
volatile uint8_t  KB_LED_Last_Status = 0x00;
volatile uint8_t  KB_LED_Cur_Status  = 0x00;

/* Endpoint idle flags, set to 1 by the USBFS IN-complete interrupt. */
volatile uint8_t  KM_EP1_Idle = 0x01;
volatile uint8_t  KM_EP2_Idle = 0x01;

/* Key event bits produced by the TIM2 10 ms interrupt. */
volatile uint8_t  KM_KeyEvents = 0x00;

/* Debounce state, owned by the TIM2 interrupt. bit = 1 means pressed. */
static uint8_t  Key_Stable = 0x00;
static uint8_t  Key_Count[ 4 ] = { 0 };

/* Keyboard string state machine */
typedef enum
{
    KB_IDLE = 0,
    KB_SEND_PRESS,                                  /* load key-down report      */
    KB_WAIT_PRESS_DONE,                             /* wait host takes key-down  */
    KB_SEND_RELEASE                                 /* load all-zero report      */
} KB_State_t;

static KB_State_t  kb_state = KB_IDLE;
static uint8_t     kb_index = 0;
static uint16_t    kb_timer = 0;

/* Mouse state machine */
typedef enum
{
    MS_IDLE = 0,
    MS_MOVE_RIGHT,                                  /* load X = +30 report       */
    MS_MOVE_STOP,                                   /* load all-zero report      */
    MS_CLICK_PRESS,                                 /* load button-down report   */
    MS_CLICK_HOLD,                                  /* keep button down 60 ms    */
    MS_CLICK_RELEASE                                /* load button-up report     */
} MS_State_t;

static MS_State_t  ms_state = MS_IDLE;
static uint8_t     ms_button = 0x00;
static uint16_t    ms_timer = 0;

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
 * @fn      KB_SendReport
 *
 * @brief   Load one 8-byte keyboard report into EP1 IN if the endpoint is
 *          idle. Returns immediately when the previous report has not been
 *          taken by the host yet (no blocking delay).
 *
 * @return  1 = loaded, 0 = endpoint busy / refused.
 */
static uint8_t KB_SendReport( uint8_t *report )
{
    if( KM_EP1_Idle == 0 )
    {
        return 0;
    }

    KM_EP1_Idle = 0;
    if( USBFS_Endp_DataUp( DEF_UEP1, report, 8, DEF_UEP_CPY_LOAD ) != READY )
    {
        KM_EP1_Idle = 1;                            /* keep retrying later */
        return 0;
    }
    return 1;
}

/*********************************************************************
 * @fn      MS_SendReport
 *
 * @brief   Load one 4-byte mouse report into EP2 IN if the endpoint is idle.
 *
 * @param   buttons - bit0 left, bit1 right
 *          x, y    - relative movement, -127 ~ 127
 *          wheel   - wheel delta
 *
 * @return  1 = loaded, 0 = endpoint busy / refused.
 */
static uint8_t MS_SendReport( uint8_t buttons, int8_t x, int8_t y, int8_t wheel )
{
    uint8_t report[ 4 ];

    if( KM_EP2_Idle == 0 )
    {
        return 0;
    }

    report[ 0 ] = buttons;
    report[ 1 ] = (uint8_t)x;
    report[ 2 ] = (uint8_t)y;
    report[ 3 ] = (uint8_t)wheel;

    KM_EP2_Idle = 0;
    if( USBFS_Endp_DataUp( DEF_UEP2, report, 4, DEF_UEP_CPY_LOAD ) != READY )
    {
        KM_EP2_Idle = 1;
        return 0;
    }
    return 1;
}

/*********************************************************************
 * @fn      KB_Task
 *
 * @brief   Keyboard string state machine, called once per millisecond:
 *          SEND_PRESS -> WAIT_PRESS_DONE -> SEND_RELEASE -> (next char)
 *          Never blocks: waits for KM_EP1_Idle, with a timeout protection.
 */
static void KB_Task( void )
{
    uint8_t modifier, keycode;
    uint8_t report[ 8 ];

    switch( kb_state )
    {
        case KB_SEND_PRESS:
            AsciiToHid( KEY1_DEMO_TEXT[ kb_index ], &modifier, &keycode );
            memset( report, 0x00, sizeof( report ) );
            report[ 0 ] = modifier;
            report[ 2 ] = keycode;
            if( KB_SendReport( report ) )
            {
                kb_timer = 0;
                kb_state = KB_WAIT_PRESS_DONE;
            }
            else if( ++kb_timer >= KM_TX_TIMEOUT_MS )
            {
                kb_state = KB_IDLE;                 /* host not polling, give up */
            }
            break;

        case KB_WAIT_PRESS_DONE:
            if( KM_EP1_Idle )
            {
                kb_timer = 0;
                kb_state = KB_SEND_RELEASE;
            }
            else if( ++kb_timer >= KM_TX_TIMEOUT_MS )
            {
                kb_state = KB_IDLE;
            }
            break;

        case KB_SEND_RELEASE:
            memset( report, 0x00, sizeof( report ) );
            if( KB_SendReport( report ) )
            {
                kb_timer = 0;
                kb_index++;
                if( KEY1_DEMO_TEXT[ kb_index ] == '\0' )
                {
                    kb_state = KB_IDLE;             /* string finished */
                }
                else
                {
                    kb_state = KB_SEND_PRESS;       /* waits for EP1 idle first */
                }
            }
            else if( ++kb_timer >= KM_TX_TIMEOUT_MS )
            {
                kb_state = KB_IDLE;
            }
            break;

        case KB_IDLE:
        default:
            break;
    }
}

/*********************************************************************
 * @fn      MS_Task
 *
 * @brief   Mouse state machine, called once per millisecond. Never blocks.
 */
static void MS_Task( void )
{
    switch( ms_state )
    {
        case MS_MOVE_RIGHT:
            if( MS_SendReport( 0x00, MOUSE_MOVE_STEP, 0, 0 ) )
            {
                ms_timer = 0;
                ms_state = MS_MOVE_STOP;
            }
            else if( ++ms_timer >= KM_TX_TIMEOUT_MS )
            {
                ms_state = MS_IDLE;
            }
            break;

        case MS_MOVE_STOP:
            if( MS_SendReport( 0x00, 0, 0, 0 ) )
            {
                ms_state = MS_IDLE;
            }
            else if( ++ms_timer >= KM_TX_TIMEOUT_MS )
            {
                ms_state = MS_IDLE;
            }
            break;

        case MS_CLICK_PRESS:
            if( MS_SendReport( ms_button, 0, 0, 0 ) )
            {
                ms_timer = 0;
                ms_state = MS_CLICK_HOLD;
            }
            else if( ++ms_timer >= KM_TX_TIMEOUT_MS )
            {
                ms_state = MS_IDLE;
            }
            break;

        case MS_CLICK_HOLD:
            if( ++ms_timer >= MS_CLICK_HOLD_MS )
            {
                ms_state = MS_CLICK_RELEASE;
            }
            break;

        case MS_CLICK_RELEASE:
            if( MS_SendReport( 0x00, 0, 0, 0 ) )
            {
                ms_state = MS_IDLE;
            }
            else if( ++ms_timer >= KM_TX_TIMEOUT_MS )
            {
                ms_state = MS_IDLE;
            }
            break;

        case MS_IDLE:
        default:
            break;
    }
}

/*********************************************************************
 * @fn      KM_KeyPoll_10ms
 *
 * @brief   Called from TIM2_IRQHandler every 10 ms. Samples PA0~PA3
 *          (pull-up input, pressed = low), debounces with 2 consecutive
 *          samples (20 ms), and sets a one-shot event bit on press edge.
 *          No USB call is made here.
 */
void KM_KeyPoll_10ms( void )
{
    uint8_t raw_pressed, bit, i;

    raw_pressed = (uint8_t)( ( ~GPIOA->INDR ) & 0x0F );     /* PA0~PA3, active low */

    for( i = 0; i < 4; i++ )
    {
        bit = (uint8_t)( 1 << i );
        if( ( raw_pressed & bit ) != ( Key_Stable & bit ) )
        {
            if( ++Key_Count[ i ] >= KEY_DEBOUNCE_SAMPLES )
            {
                Key_Count[ i ] = 0;
                Key_Stable ^= bit;
                if( Key_Stable & bit )
                {
                    KM_KeyEvents |= bit;            /* released -> pressed only */
                }
            }
        }
        else
        {
            Key_Count[ i ] = 0;
        }
    }
}

/*********************************************************************
 * @fn      KM_App_Init
 *
 * @brief   PA0~PA3 pull-up input for KEY1~KEY4; TIM2 time base 10 ms.
 */
void KM_App_Init( void )
{
    GPIO_InitTypeDef GPIO_InitStructure = { 0 };
    TIM_TimeBaseInitTypeDef  TIM_InitStructure = { 0 };

    RCC_APB2PeriphClockCmd( RCC_APB2Periph_GPIOA, ENABLE );
    RCC_APB1PeriphClockCmd( RCC_APB1Periph_TIM2, ENABLE );

    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;          /* internal pull-up */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init( GPIOA, &GPIO_InitStructure );

    /* TIM2 clock = 96 MHz: 96 MHz / 9600 = 10 kHz, / 100 = 100 Hz = 10 ms */
    TIM_InitStructure.TIM_Period        = 100 - 1;
    TIM_InitStructure.TIM_Prescaler     = 9600 - 1;
    TIM_InitStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_InitStructure.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit( TIM2, &TIM_InitStructure );

    TIM_ClearITPendingBit( TIM2, TIM_IT_Update );
    TIM_ITConfig( TIM2, TIM_IT_Update, ENABLE );
    NVIC_EnableIRQ( TIM2_IRQn );
    TIM_Cmd( TIM2, ENABLE );
}

/*********************************************************************
 * @fn      KM_App_Reset
 *
 * @brief   Abort both state machines and clear pending events (called when
 *          the USB bus is not enumerated).
 */
void KM_App_Reset( void )
{
    kb_state = KB_IDLE;
    kb_index = 0;
    kb_timer = 0;
    ms_state = MS_IDLE;
    ms_timer = 0;
    KM_KeyEvents = 0x00;
}

/*********************************************************************
 * @fn      KM_App_Task
 *
 * @brief   Main loop task, call every 1 ms. Consumes key events and runs
 *          the keyboard / mouse state machines.
 */
void KM_App_Task( void )
{
    uint8_t events;

    if( USBFS_DevEnumStatus == 0 )
    {
        KM_App_Reset( );
        return;
    }

    /* Take and clear the event bits: an event arriving while the same
     * direction is busy is dropped, which is acceptable for this demo. */
    events = KM_KeyEvents;
    KM_KeyEvents = 0x00;

    if( ( events & KEY1_EVENT ) && ( kb_state == KB_IDLE ) )
    {
        kb_index = 0;
        kb_timer = 0;
        kb_state = KB_SEND_PRESS;
    }

    if( ms_state == MS_IDLE )
    {
        if( events & KEY2_EVENT )
        {
            ms_timer = 0;
            ms_state = MS_MOVE_RIGHT;
        }
        else if( events & KEY3_EVENT )
        {
            ms_button = MOUSE_BTN_LEFT;
            ms_timer = 0;
            ms_state = MS_CLICK_PRESS;
        }
        else if( events & KEY4_EVENT )
        {
            ms_button = MOUSE_BTN_RIGHT;
            ms_timer = 0;
            ms_state = MS_CLICK_PRESS;
        }
    }

    KB_Task( );
    MS_Task( );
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